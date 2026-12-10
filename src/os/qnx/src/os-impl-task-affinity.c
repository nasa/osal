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
 *
 * This file Contains all of the api calls for manipulating the task affinity
 * on the QNX operating system.
 */

/****************************************************************************************
                                    INCLUDE FILES
 ***************************************************************************************/

/*
 * Inclusions Defined by OSAL layer.
 *
 */

#include "osconfig.h"
#include "common_types.h"
#include "osapi-printf.h"
#include "os-posix.h"
#include "os-impl-tasks.h"
#include "os-shared-idmap.h"
#include "osapi-task-affinity.h"

/*
**  System Include Files
*/
#include <stdio.h>
#include <string.h>
#include <errno.h>
#include <time.h>
#include <stdlib.h>
#include <pthread.h>
#include <process.h>
#include <errno.h>
#include <sys/syspage.h>
#include <sys/neutrino.h>
#include <unistd.h>

int pthread_setname_np(pthread_t thread, const char *name);

/****************************************************************************************
                                     DEFINES
 ***************************************************************************************/
#define OS_QNX_MAX_CPUS 64

/**
 * @brief QNX cpuset affinity structure
 *
 * This is used to represent the cpuset/affinity required by the QNX
 * operating system (struct _thread_runmask) to set the runmask and inherit mask.
 *
 * Applications should not directly access fields within this structure,
 * as the pointer configuration may change based on the number of processors in
 * the running system.
 */
typedef struct
{
    int32  size; /**< The size of the QNX run/inherit mask */
    uint32 affinity_masks[((OS_QNX_MAX_CPUS + 31) / 32)
                          * 2]; /**< The QNX run and inherit masks storage (supports maximum number of processors) */
} OS_QNX_cpuset_t;

/****************************************************************************************
                                 Local Helper Routines
 ***************************************************************************************/

/**
 * @brief Initialize and zero the cpuset/affinity structure
 *
 * @param[in]  cpuset The cpuset/affinity structure
 *
 */
void OS_QNX_CpusetZero(OS_QNX_cpuset_t *cpuset)
{
    int32 MaskSize = RMSK_SIZE(_syspage_ptr->num_cpu);

    /* Initialize/zero cpuset structure */
    memset(cpuset, 0x0, sizeof(OS_QNX_cpuset_t));

    /* Set size of run mask and inherit mask */
    cpuset->size = MaskSize;

    /* In QNX the structure to control a thread's processor affinity contains
    ** three fields: size, runmask (the processor affinity) and inherit mask.
    ** The size of the masks (and hence the size of the structure) depends on
    ** the number of processors on your system. Verify that the cpuset structure
    ** has enought storage for the number of cpus in the system.
    */
    if ((sizeof(int32) + (sizeof(uint32) * MaskSize * 2)) > sizeof(OS_QNX_cpuset_t))
    {
        OS_printf(" Not enough storage for QNX cpuset run and inherit mask: %s:%i \n", __func__, __LINE__);
    }
}

/**
 * @brief Set the corresponding cpu bit in the cpuset/affinity structure
 *
 * @param[in]  cpuset The cpuset/affinity structure
 * @param[in]  cpu    The cpu number to configure in cpuset/affinity structure
 *
 */
void OS_QNX_CpusetSetCore(OS_QNX_cpuset_t *cpuset, int cpu)
{
    uint32 *RunMaskPtr;
    uint32 *InheritMaskPtr;

    /* init affiniity mask pointers */
    RunMaskPtr     = &cpuset->affinity_masks[0];
    InheritMaskPtr = &cpuset->affinity_masks[cpuset->size];

    RMSK_SET(cpu, RunMaskPtr);
    RMSK_SET(cpu, InheritMaskPtr);
}

/**
 * @brief Clear the corresponding cpu bit in the cpuset/affinity structure
 *
 * @param[in]  cpuset The cpuset/affinity structure
 * @param[in]  cpu    The cpu number to configure in cpuset/affinity structure
 *
 */
void OS_QNX_CpusetClearCore(OS_QNX_cpuset_t *cpuset, int cpu)
{
    uint32 *RunMaskPtr;
    uint32 *InheritMaskPtr;

    /* init affiniity mask pointers */
    RunMaskPtr     = &cpuset->affinity_masks[0];
    InheritMaskPtr = &cpuset->affinity_masks[cpuset->size];

    RMSK_CLR(cpu, RunMaskPtr);
    RMSK_CLR(cpu, InheritMaskPtr);
}

/**
 * @brief Indicates if the corresponding cpu bit in the cpuset/affinity structure is set
 *
 * @param[in]  cpuset The cpuset/affinity structure
 * @param[in]  cpu    The cpu number to configure in cpuset/affinity structure
 *
 * @return     uint32 Indicates if cpu number is set in cpuset/affinity structure
 */
uint32 OS_QNX_CpusetIsSetCore(OS_QNX_cpuset_t *cpuset, int cpu)
{
    uint32 *RunMaskPtr;
    uint32 *InheritMaskPtr;

    /* init affiniity mask pointers */
    RunMaskPtr     = &cpuset->affinity_masks[0];
    InheritMaskPtr = &cpuset->affinity_masks[cpuset->size];

    return (RMSK_ISSET(cpu, RunMaskPtr) & RMSK_ISSET(cpu, InheritMaskPtr));
}

/**
 * @brief Set the corresponding cpu bit in the runmask of the cpuset/affinity structure
 *
 * @param[in]  cpuset The cpuset/affinity structure
 * @param[in]  cpu    The cpu number to configure in cpuset/affinity structure
 *
 */
void OS_QNX_CpusetSetCoreRunMask(OS_QNX_cpuset_t *cpuset, int cpu)
{
    uint32 *RunMaskPtr;

    /* init affiniity mask pointers */
    RunMaskPtr = &cpuset->affinity_masks[0];

    RMSK_SET(cpu, RunMaskPtr);
}

/**
 * @brief Clear the corresponding cpu bit in the runmask of the cpuset/affinity structure
 *
 * @param[in]  cpuset The cpuset/affinity structure
 * @param[in]  cpu    The cpu number to configure in cpuset/affinity structure
 *
 */
void OS_QNX_CpusetClearCoreRunMask(OS_QNX_cpuset_t *cpuset, int cpu)
{
    uint32 *RunMaskPtr;

    /* init affiniity mask pointers */
    RunMaskPtr = &cpuset->affinity_masks[0];

    RMSK_CLR(cpu, RunMaskPtr);
}

/**
 * @brief Indicates if the corresponding cpu bit in the runmask of the cpuset/affinity structure is set
 *
 * @param[in]  cpuset The cpuset/affinity structure
 * @param[in]  cpu    The cpu number to configure in cpuset/affinity structure
 *
 * @return     uint32 Indicates if cpu number is set in cpuset/affinity structure
 */
uint32 OS_QNX_CpusetIsSetCoreRunMask(OS_QNX_cpuset_t *cpuset, int cpu)
{
    uint32 *RunMaskPtr;

    /* init affiniity mask pointers */
    RunMaskPtr = &cpuset->affinity_masks[0];

    return (RMSK_ISSET(cpu, RunMaskPtr));
}

/**
 * @brief Set the corresponding cpu bit in the inherit mask of the cpuset/affinity structure
 *
 * @param[in]  cpuset The cpuset/affinity structure
 * @param[in]  cpu    The cpu number to configure in cpuset/affinity structure
 *
 */
void OS_QNX_CpusetSetCoreInheritMask(OS_QNX_cpuset_t *cpuset, int cpu)
{
    uint32 *InheritMaskPtr;

    /* init affiniity mask pointers */
    InheritMaskPtr = &cpuset->affinity_masks[cpuset->size];

    RMSK_SET(cpu, InheritMaskPtr);
}

/**
 * @brief Clear the corresponding cpu bit in the inherit mask of the cpuset/affinity structure
 *
 * @param[in]  cpuset The cpuset/affinity structure
 * @param[in]  cpu    The cpu number to configure in cpuset/affinity structure
 *
 */
void OS_QNX_CpusetClearCoreInheritMask(OS_QNX_cpuset_t *cpuset, int cpu)
{
    uint32 *InheritMaskPtr;

    /* init affiniity mask pointers */
    InheritMaskPtr = &cpuset->affinity_masks[cpuset->size];

    RMSK_CLR(cpu, InheritMaskPtr);
}

/**
 * @brief Indicates if the corresponding cpu bit in the inherit mask of the cpuset/affinity structure is set
 *
 * @param[in]  cpuset The cpuset/affinity structure
 * @param[in]  cpu    The cpu number to configure in cpuset/affinity structure
 *
 * @return     uint32 Indicates if cpu number is set in cpuset/affinity structure
 */
uint32 OS_QNX_CpusetIsSetCoreInheritMask(OS_QNX_cpuset_t *cpuset, int cpu)
{
    uint32 *InheritMaskPtr;

    /* init affiniity mask pointers */
    InheritMaskPtr = &cpuset->affinity_masks[cpuset->size];

    return (RMSK_ISSET(cpu, InheritMaskPtr));
}

/* Define the function used by the OSAL initialization */
uint32 OS_TaskAffinity_Proc_Conf(void)
{
    return (uint32)(_syspage_ptr->num_cpu);
}

/****************************************************************************************
                                 Named File API
 ***************************************************************************************/

/*
 * ----------------------------------------------------------------------
 * The OS_TaskAffinityGetCoresConfigured() is an api call  to obtain information from OS
 * for the number of configured cores
 *
 * Returns the number of configured cores
 * ----------------------------------------------------------------------
 */
uint32 OS_TaskAffinityGetCoresConfigured_Impl(void)
{
    return OS_TaskAffinity_Proc_Conf();
}

/*
 * ----------------------------------------------------------------------
 * The OS_TaskAffinitySetAffinity() is an api call to set affinity to a task
 *
 * Sets an affinity from cpuset to task with provided task_id
 * ----------------------------------------------------------------------
 */
int32 OS_TaskAffinitySetAffinity_Impl(const OS_object_token_t *token, const OS_cpuset_t cpuset)
{
    OS_QNX_cpuset_t                 lcl_cpuset;
    OS_impl_task_internal_record_t *impl;
    int                             return_value;
    uint32                          i;
    uint32                          num_cores;
    int32                           Status;

    impl = OS_OBJECT_TABLE_GET(OS_impl_task_table, *token);

    /* Intitialize and zero cpuset */
    OS_QNX_CpusetZero(&lcl_cpuset);

    /* Get number of available cores */
    num_cores = OS_TaskAffinityGetCoresConfigured();

    /* Populate POSIX cpuset from OSAL CPU Set using the macro */
    for (i = 0; (i < OS_MAX_CPUS) && (i < num_cores); i++)
    {
        /* Check if the bit is set in the OSAL structure */
        if (OS_CPUSET_ISSET(i, &cpuset))
        {
            /* If it is, set the corresponding bit in the POSIX structure */
            OS_QNX_CpusetSetCore(&lcl_cpuset, i);
        }
    }

    /* Set the runmask and get inherit mask */
    return_value = ThreadCtlExt(0, (int)impl->id, _NTO_TCTL_RUNMASK_GET_AND_SET_INHERIT, (void *)&lcl_cpuset);

    /* Check return status, ThreadCtlExt guarantees a return value of -1 on error.
    ** If an error occurs, ThreadCtlExt returns -1 and set errno. Any other value
    ** returned indicates success.
    */
    if (return_value != -1)
    {
        Status = OS_SUCCESS;
    }
    else
    {
        OS_DEBUG("ThreadCtlExt: _NTO_TCTL_RUNMASK_GET_AND_SET_INHERIT Failed [(%i) %s ]\n", errno, strerror(errno));
        Status = OS_ERROR;
    }

    return Status;
}

/*
 * ----------------------------------------------------------------------
 * The OS_TaskAffinityGetAffinity() is an api call to get affinity to a task
 *
 * Writes affinity to cpuset from task with provided task_id
 * ----------------------------------------------------------------------
 */
int32 OS_TaskAffinityGetAffinity_Impl(const OS_object_token_t *token, OS_cpuset_t *cpuset)
{
    OS_QNX_cpuset_t                 local_cpuset;
    OS_impl_task_internal_record_t *impl;
    int                             return_value;
    uint32                          i;
    int32                           Status;

    impl = OS_OBJECT_TABLE_GET(OS_impl_task_table, *token);

    /* Intitialize and zero cpuset */
    OS_QNX_CpusetZero(&local_cpuset);

    /* Get the runmask and inherit mask when passing cpuset set to zero */
    return_value = ThreadCtlExt(0, (int)impl->id, _NTO_TCTL_RUNMASK_GET_AND_SET_INHERIT, (void *)&local_cpuset);

    /* Check return status, ThreadCtlExt guarantees a return value of -1 on error.
    ** If an error occurs, ThreadCtlExt returns -1 and set errno. Any other value
    ** returned indicates success.
    */
    if (return_value != -1)
    {
        /* Clear the OSAL affinity mask using the macro */
        OS_CPUSET_ZERO(cpuset);

        /* Populate the OSAL affinity mask from the POSIX mask */
        for (i = 0; (i < OS_MAX_CPUS) && (i < OS_TaskAffinityGetCoresConfigured()); i++)
        {
            /* If the bit is set in the POSIX structure */
            if (OS_QNX_CpusetIsSetCore(&local_cpuset, i))
            {
                /* set the corresponding bit in the OSAL structure */
                OS_CPUSET_SET(i, cpuset);
            }
        }

        Status = OS_SUCCESS;
    }
    else
    {
        OS_DEBUG("ThreadCtlExt: _NTO_TCTL_RUNMASK_GET_AND_SET_INHERIT Failed [(%i) %s ]\n", errno, strerror(errno));
        Status = OS_ERROR;
    }

    return Status;
}
