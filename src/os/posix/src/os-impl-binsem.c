/************************************************************************
 * NASA Docket No. GSC-19,200-1, and identified as "cFS Draco"
 *
 * Copyright (c) 2023 United States Government as represented by the
 * Administrator of the National Aeronautics and Space Administration.
 * All Rights Reserved.
 *
 * Licensed under the Apache License, Version 2.0 (the "License"); you may
 * not use this file except in compliance with the License. You may obtain
 * a copy of the License at http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 ************************************************************************/

/**
 * \file
 * \ingroup  posix
 * \author   joseph.p.hickey@nasa.gov
 *
 * Purpose: This file contains some of the OS APIs abstraction layer
 *    implementation for POSIX
 */

/****************************************************************************************
                                    INCLUDE FILES
 ***************************************************************************************/

#include "os-posix.h"
#include "os-shared-idmap.h"
#include "os-shared-binsem.h"
#include "os-impl-binsem.h"

/*
 * This controls the maximum time that the calling thread will wait to
 * acquire the condition mutex before returning an error.
 *
 * Under normal conditions, this lock is held by giving/taking threads very
 * briefly, so the lock should be available with minimal delay.  However,
 * if the "taking" thread is canceled or exits abnormally without releasing the
 * lock, it means any other task accessing the sem can get blocked indefinitely.
 *
 * There should be no reason for a user to configure this, as it should
 * not be relevant in a normally operating system.  This only prevents a
 * deadlock condition in off-nominal circumstances.
 */
#define OS_POSIX_BINSEM_MAX_WAIT_SECONDS 2

/* Tables where the OS object information is stored */
OS_impl_binsem_internal_record_t OS_impl_bin_sem_table[OS_MAX_BIN_SEMAPHORES];

/*---------------------------------------------------------------------------------------
 * Helper function for acquiring the mutex when beginning a binary sem operation
 * This uses timedlock to avoid waiting forever, and is put into a wrapper function
 * to avoid pending forever.  The code should never pend on these for a long time.
 ----------------------------------------------------------------------------------------*/
int32 OS_Posix_BinSemAcquireMutex(pthread_mutex_t *mut)
{
    struct timespec timeout;

    if (clock_gettime(CLOCK_REALTIME, &timeout) != 0)
    {
        return OS_SEM_FAILURE;
    }

    timeout.tv_sec += OS_POSIX_BINSEM_MAX_WAIT_SECONDS;

    if (pthread_mutex_timedlock(mut, &timeout) != 0)
    {
        return OS_SEM_FAILURE;
    }

    return OS_SUCCESS;
}

/*---------------------------------------------------------------------------------------
 * Helper function for releasing the mutex in case the thread
 * executing pthread_condwait() is canceled.
 ----------------------------------------------------------------------------------------*/
void OS_Posix_BinSemReleaseMutex(void *mut)
{
    pthread_mutex_unlock(mut);
}

/*---------------------------------------------------------------------------------------
 * Helper function run when a thread leaves a take call, either normally or because
 * it was canceled while pending.  Drops the waiter count and releases the mutex.
 * If a delete is waiting for pending threads to leave, the last one out wakes it.
 ----------------------------------------------------------------------------------------*/
static void OS_Posix_BinSemTakeCleanup(void *arg)
{
    OS_impl_binsem_internal_record_t *sem = arg;

    --sem->waiters;
    if (sem->delete_request && sem->waiters == 0)
    {
        pthread_cond_broadcast(&(sem->cv));
    }

    pthread_mutex_unlock(&(sem->id));
}

/****************************************************************************************
                               BINARY SEMAPHORE API
 ***************************************************************************************/

/*
 * Note that the pthreads world does not provide VxWorks-style binary semaphores that the OSAL API is modeled after.
 * Instead, semaphores are simulated using pthreads mutexes, condition variables, and a bit of internal state.
 *
 * IMPORTANT: the side effect of this is that Binary Semaphores are not usable from signal handlers / ISRs.
 * Use Counting Semaphores instead.
 */

/*---------------------------------------------------------------------------------------
   Name: OS_Posix_BinSemAPI_Impl_Init

   Purpose: Initialize the Binary Semaphore data structures

 ----------------------------------------------------------------------------------------*/
int32 OS_Posix_BinSemAPI_Impl_Init(void)
{
    memset(OS_impl_bin_sem_table, 0, sizeof(OS_impl_bin_sem_table));
    return OS_SUCCESS;
}

/*----------------------------------------------------------------
 *
 *  Purpose: Implemented per internal OSAL API
 *           See prototype for argument/return detail
 *
 *-----------------------------------------------------------------*/
int32 OS_BinSemCreate_Impl(const OS_object_token_t *token, uint32 initial_value, uint32 options)
{
    int                               ret;
    int                               attr_created;
    int                               mutex_created;
    int                               cond_created;
    int32                             return_code;
    pthread_mutexattr_t               mutex_attr;
    OS_impl_binsem_internal_record_t *sem;

    /*
     * This preserves a bit of pre-existing functionality that was particular to binary sems:
     * if the initial value is greater than 1 it just silently used 1 without error.
     * (by contrast the counting semaphore will return an error)
     */
    if (initial_value > 1)
    {
        initial_value = 1;
    }

    attr_created  = 0;
    mutex_created = 0;
    cond_created  = 0;
    sem           = OS_OBJECT_TABLE_GET(OS_impl_bin_sem_table, *token);
    memset(sem, 0, sizeof(*sem));

    do
    {
        /*
         ** Initialize the pthread mutex attribute structure with default values
         */
        ret = pthread_mutexattr_init(&mutex_attr);
        if (ret != 0)
        {
            OS_DEBUG("Error: pthread_mutexattr_init failed: %s\n", strerror(ret));
            return_code = OS_SEM_FAILURE;
            break;
        }

        /* After this point, the attr object should be destroyed before return */
        attr_created = 1;

        /*
         ** Use priority inheritance
         */
        ret = pthread_mutexattr_setprotocol(&mutex_attr, PTHREAD_PRIO_INHERIT);
        if (ret != 0)
        {
            OS_DEBUG("Error: pthread_mutexattr_setprotocol failed: %s\n", strerror(ret));
            return_code = OS_SEM_FAILURE;
            break;
        }

        /*
         ** Initialize the mutex that is used with the condition variable
         */
        ret = pthread_mutex_init(&(sem->id), &mutex_attr);
        if (ret != 0)
        {
            OS_DEBUG("Error: pthread_mutex_init failed: %s\n", strerror(ret));
            return_code = OS_SEM_FAILURE;
            break;
        }

        mutex_created = 1;

        /*
         ** Initialize the condition variable
         */
        ret = pthread_cond_init(&(sem->cv), NULL);
        if (ret != 0)
        {
            OS_DEBUG("Error: pthread_cond_init failed: %s\n", strerror(ret));
            return_code = OS_SEM_FAILURE;
            break;
        }

        cond_created = 1;

        /*
         * Check sem call, avoids unreachable destroy logic
         */
        ret = pthread_cond_signal(&(sem->cv));
        if (ret != 0)
        {
            OS_DEBUG("Error: initial pthread_cond_signal failed: %s\n", strerror(ret));
            return_code = OS_SEM_FAILURE;
            break;
        }

        /*
         ** fill out the proper OSAL table fields
         */

        sem->current_value = initial_value;

        return_code = OS_SUCCESS;
    } while (0);

    /* Clean up resources if the operation failed */
    if (return_code != OS_SUCCESS)
    {
        if (mutex_created)
        {
            pthread_mutex_destroy(&(sem->id));
        }
        if (cond_created)
        {
            pthread_cond_destroy(&(sem->cv));
        }
    }

    if (attr_created)
    {
        /* Done with the attribute object -
         * this call is a no-op in linux - but for other implementations if
         * the create call allocated something this should free it
         */
        pthread_mutexattr_destroy(&mutex_attr);
    }

    return return_code;
}

/*----------------------------------------------------------------
 *
 *  Purpose: Implemented per internal OSAL API
 *           See prototype for argument/return detail
 *
 *-----------------------------------------------------------------*/
int32 OS_BinSemDelete_Impl(const OS_object_token_t *token)
{
    OS_impl_binsem_internal_record_t *sem;
    int32                             return_code;
    struct timespec                   timeout;

    sem = OS_OBJECT_TABLE_GET(OS_impl_bin_sem_table, *token);

    if (OS_Posix_BinSemAcquireMutex(&(sem->id)) != OS_SUCCESS)
    {
        return OS_SEM_FAILURE;
    }

    /* if canceled while waiting below, the mutex must still be released */
    pthread_cleanup_push(OS_Posix_BinSemReleaseMutex, &(sem->id));

    return_code = OS_SUCCESS;

    /*
     * Since glibc 2.25, pthread_cond_destroy() blocks until every thread
     * waiting on the condition variable has left it, rather than returning
     * EBUSY.  A task pending in OS_BinSemTake() would therefore make the delete
     * block forever.  Instead, release the pending tasks with an error (as
     * RTEMS does when a semaphore is deleted) and wait for them to leave before
     * destroying anything.
     */
    if (sem->waiters > 0)
    {
        sem->delete_request = 1;
        pthread_cond_broadcast(&(sem->cv));

        if (clock_gettime(CLOCK_REALTIME, &timeout) != 0)
        {
            return_code = OS_SEM_FAILURE;
        }
        else
        {
            timeout.tv_sec += OS_POSIX_BINSEM_MAX_WAIT_SECONDS;
        }

        while (return_code == OS_SUCCESS && sem->waiters > 0)
        {
            if (pthread_cond_timedwait(&(sem->cv), &(sem->id), &timeout) == ETIMEDOUT)
            {
                return_code = OS_SEM_FAILURE;
            }
        }

        if (return_code != OS_SUCCESS)
        {
            /* the pending tasks did not leave, so the sem cannot be deleted at this time */
            sem->delete_request = 0;
        }
    }

    pthread_cleanup_pop(true);

    if (return_code == OS_SUCCESS)
    {
        if (pthread_cond_destroy(&(sem->cv)) != 0)
        {
            /* sem could be busy, i.e. some task is pending on it already.
             * that means it cannot be deleted at this time. */
            return_code = OS_SEM_FAILURE;
        }
        else
        {
            /* Now that the CV is destroyed this sem is unusable,
             * so we must do our best to clean everything else.  Even if cleanup
             * does not fully work, returning anything other than OS_SUCCESS would
             * suggest to the caller that the sem is still usable which it is not.
             */

            /* destroy the associated mutex --
             * Note that this might fail if the mutex is locked,
             * but there is no sane way to recover from that (see above). */
            pthread_mutex_destroy(&(sem->id));
        }
    }

    return return_code;
}

/*----------------------------------------------------------------
 *
 *  Purpose: Implemented per internal OSAL API
 *           See prototype for argument/return detail
 *
 *-----------------------------------------------------------------*/
int32 OS_BinSemGive_Impl(const OS_object_token_t *token)
{
    OS_impl_binsem_internal_record_t *sem;

    sem = OS_OBJECT_TABLE_GET(OS_impl_bin_sem_table, *token);

    /*
     * Note there is a possibility that another thread is concurrently taking this sem,
     * and has just checked the current_value but not yet inside the cond_wait call.
     *
     * To address this possibility - the lock must be taken here.  This is unfortunate
     * as it means there may be a task switch when _giving_ a binary semaphore.  But the
     * alternative of having a BinSemGive not wake up the other thread is a bigger issue.
     *
     * Counting sems do not suffer from this, as there is a native POSIX mechanism for those.
     *
     * Note: This lock should be readily available, with only minimal delay if any.
     * If a long delay occurs here, it means something is fundamentally wrong.
     */

    /* Lock the mutex ( not the table! ) */
    if (OS_Posix_BinSemAcquireMutex(&sem->id) != OS_SUCCESS)
    {
        return OS_SEM_FAILURE;
    }

    /* Binary semaphores are always set as "1" when given */
    sem->current_value = 1;

    /* unblock one thread that is waiting on this sem */
    pthread_cond_signal(&(sem->cv));

    pthread_mutex_unlock(&(sem->id));

    return OS_SUCCESS;
}

/*----------------------------------------------------------------
 *
 *  Purpose: Implemented per internal OSAL API
 *           See prototype for argument/return detail
 *
 *-----------------------------------------------------------------*/
int32 OS_BinSemFlush_Impl(const OS_object_token_t *token)
{
    OS_impl_binsem_internal_record_t *sem;

    sem = OS_OBJECT_TABLE_GET(OS_impl_bin_sem_table, *token);

    /* Lock the mutex ( not the table! ) */
    if (OS_Posix_BinSemAcquireMutex(&sem->id) != OS_SUCCESS)
    {
        return OS_SEM_FAILURE;
    }

    /* increment the flush counter.  Any other threads that are
     * currently pending in SemTake() will see the counter change and
     * return _without_ modifying the semaphore count.
     */
    ++sem->flush_request;

    /* unblock all threads that are be waiting on this sem */
    pthread_cond_broadcast(&(sem->cv));

    pthread_mutex_unlock(&(sem->id));

    return OS_SUCCESS;
}

/*---------------------------------------------------------------------------------------
   Name: OS_GenericBinSemTake_Impl

   Purpose: Helper function that takes a simulated binary semaphore with a "timespec" timeout
            If the value is zero this will block until either the value
            becomes nonzero (via SemGive) or the semaphore gets flushed.

---------------------------------------------------------------------------------------*/
static int32 OS_GenericBinSemTake_Impl(const OS_object_token_t *token, const struct timespec *timeout)
{
    sig_atomic_t                      flush_count;
    int32                             return_code;
    OS_impl_binsem_internal_record_t *sem;

    sem = OS_OBJECT_TABLE_GET(OS_impl_bin_sem_table, *token);

    /*
     * Note - this lock should be quickly available - should not delay here.
     * The main delay is in the pthread_cond_wait() below.
     */
    /* Lock the mutex ( not the table! ) */
    if (OS_Posix_BinSemAcquireMutex(&sem->id) != OS_SUCCESS)
    {
        return OS_SEM_FAILURE;
    }

    /* because pthread_cond_wait() is also a cancellation point,
     * this uses a cleanup handler to ensure that if canceled during this call,
     * the waiter count is dropped and the mutex is also released */
    ++sem->waiters;
    pthread_cleanup_push(OS_Posix_BinSemTakeCleanup, sem);

    return_code = OS_SUCCESS;

    /*
     * Note that for vxWorks compatibility, we need to stop pending on the semaphore
     * and return from this function under two possible circumstances:
     *
     *  a) the semaphore count was nonzero (may be pre-existing or due to a give)
     *     this is the normal case, we should decrement the count by 1 and return.
     *  b) the semaphore got "flushed"
     *     in this case ALL tasks are un-blocked and we do NOT decrement the count.
     */

    /*
     * first take a local snapshot of the flush request counter,
     * if it changes, we know that someone else called SemFlush.
     */
    flush_count = sem->flush_request;

    /* Note - the condition must be checked in a while loop because
     * even if pthread_cond_wait() returns, it does NOT guarantee that
     * the condition we are looking for has been met.
     *
     * Also if the current_value is already nonzero we will not wait.
     */
    while (sem->current_value == 0 && sem->flush_request == flush_count && !sem->delete_request)
    {
        /* Must pend until something changes */
        if (timeout == NULL)
        {
            /* wait forever */
            pthread_cond_wait(&(sem->cv), &(sem->id));
        }
        else if (pthread_cond_timedwait(&(sem->cv), &(sem->id), timeout) == ETIMEDOUT)
        {
            return_code = OS_SEM_TIMEOUT;
            break;
        }
    }

    if (sem->delete_request)
    {
        /* the semaphore is being deleted */
        return_code = OS_SEM_FAILURE;
    }
    else if (return_code == OS_SUCCESS && sem->flush_request == flush_count)
    {
        /* If the flush counter did not change, set the value to zero */
        sem->current_value = 0;
    }

    /*
     * Pop the cleanup handler.
     * Passing "true" means it will be executed, which
     * handles releasing the mutex.
     */
    pthread_cleanup_pop(true);

    return return_code;
}

/*----------------------------------------------------------------
 *
 *  Purpose: Implemented per internal OSAL API
 *           See prototype for argument/return detail
 *
 *-----------------------------------------------------------------*/
int32 OS_BinSemTake_Impl(const OS_object_token_t *token)
{
    return (OS_GenericBinSemTake_Impl(token, NULL));
}

/*----------------------------------------------------------------
 *
 *  Purpose: Implemented per internal OSAL API
 *           See prototype for argument/return detail
 *
 *-----------------------------------------------------------------*/
int32 OS_BinSemTimedWait_Impl(const OS_object_token_t *token, uint32 msecs)
{
    struct timespec ts;

    /*
     ** Compute an absolute time for the delay
     */
    OS_Posix_CompAbsDelayTime(msecs, &ts);

    return (OS_GenericBinSemTake_Impl(token, &ts));
}

/*----------------------------------------------------------------
 *
 *  Purpose: Implemented per internal OSAL API
 *           See prototype for argument/return detail
 *
 *-----------------------------------------------------------------*/
int32 OS_BinSemGetInfo_Impl(const OS_object_token_t *token, OS_bin_sem_prop_t *sem_prop)
{
    OS_impl_binsem_internal_record_t *sem;

    sem = OS_OBJECT_TABLE_GET(OS_impl_bin_sem_table, *token);

    /* put the info into the structure */
    sem_prop->value = sem->current_value;
    return OS_SUCCESS;
}
