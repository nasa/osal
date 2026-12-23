# UT Assert User Guide

## Introduction

### Purpose

UTAssert is a unit and coverage testing framework for C unit tests in OSAL and other cFS components. It is for developers who write and maintain unit tests. UTAssert makes test outcomes clear and repeatable. It records pass, failure, and diagnostic information. This information helps developers find and correct regressions. UTAssert also standardizes test logic and result reports across components.

## How To Use UT Assert

### How to get started?

Firstly, a unit test is registered with UT Assert with `UtTest_Add()`, which takes four arguments.
1. The unit test function
2. The unit test setup function
3. The unit test teardown function
4. The unit test name string

The unit test function must have a signature like `void Test_Name(void)`.

Register test cases in `UtTest_Setup()`, so declare `UtTest_Add()` in `UtTest_Setup()`.

See [Example 1](#example-1-a-simple-test-structure) to see an example of a simple unit test setup.

### What are stubs?

A test stub is a C function that replaces a dependency in a test executable. It can return a status, supply output data, or record a call. It lets us control how a dependency behaves in the context of a unit test. For example, a stub for `OS_stat()` allows us to set a deferred return code, so the next time that function returns in our unit test, it will return the return code we had set, letting us trace branches without actually causing a failure in `OS_stat`

### How to write a stub?

See [Example 2](#example-2-generate-a-stub-function).

### How to use a stub?



## How to Build Tests

## How to Run Tests

## Examples

### Example 1: A simple test structure
```c
#include "utassert.h"
#include "uttest.h"


void Test_Name(void);
void Test_Setup(void);
void Test_Teardown(void);

void Test_Setup(void)
{
    /* Setup code here */
}

void Test_Teardown(void)
{
    /* Teardown code here */
}


void Test_Name(void)
{
    UtAssert_INT32_EQ(0,0); // Will Pass
    UtAssert_INT32_EQ(1,2); // Will Fail
}

void UtTest_Setup(void)
{
    UtTest_Add(Test_Name, Test_Setup, Test_Teardown, "Test_Name");

}
```

### Example 2: Generate a stub function
```c
int32 OS_stat(const char *path, os_fstat_t *filestats)
{
    // Sets up a return buffer that allows setting return codes to work
    UT_GenStub_SetupReturnBuffer(OS_stat, int32);

    // Add parameters to the stub
    UT_GenStub_AddParam(OS_stat, const char *, path);
    UT_GenStub_AddParam(OS_stat, os_fstat_t *, filestats);

    // Execute OS_stat's default UT handler
    // TODO: Find better example, or explain default handler
    UT_GenStub_Execute(OS_stat, Basic, UT_DefaultHandler_OS_stat);

    // Returns OS_stat return value OR deferred return value
    return UT_GenStub_GetReturnValue(OS_stat, int32);
}
```


## API Reference

### Test Registration & Execution `uttest.h`

- [UtTest_Setup()](#uttest_setup)
- [UtTest_Add()](#uttest_add)

#### `UtTest_Setup()`

Test program entry point for registration.

```c
void UtTest_Setup(void);
```

**Parameters**

*None*

**Return Value**

*None*

**Usage**

`UtTest_Setup()` should call [`UtTest_Add()`]() for each test case.

**Example**

```c
void UtTest_Setup(void)
{
    UtTest_Add(Test_Example1, Test_Setup, Test_Teardown, "Test_Example1");
    UtTest_Add(Test_Example2, Test_Setup, Test_Teardown, "Test_Example2");
}
```

---

#### `UtTest_Add()`

Registers a test with optional per-test setup and teardown callbacks.

**Parameters**

| Name | Type | Direction | Description |
| :--- | :--- | :---: | :--- |
| Test | void (*)(void) |  | Main test function to call |
| Setup | void (*)(void) |  | Setup function, called before the test function |
| Teardown | void (*)(void) |  | Cleanup function, called after the test function |
| TestName | const char* | [in] | Name of test for logging purposes |

**Return Value**

*None*


**Usage**

Each callback has signature `void (*)(void)`. Returns none and has no parameters. This applies for `Test`, `Setup`, `Teardown`.

**Example**

```c
void Test_Setup(void)
{
    // test setup
}

void Test_Teardown(void)
{
    // test teardown
}

void Test_Example1(void)
{
    // assertions
}

UtTest_Add(Test_Example1, Test_Setup, Test_Teardown, "Test_Example1");
```

---

### Assertions `utassert.h`

- [UtAssert_EQ()](#utassert_eq)
- [UtAssert_NEQ()](#utassert_neq)

#### `UtAssert_EQ()`

Checks that a value equals a reference value, after converting both to a type you choose.

```c
#define UtAssert_EQ(type, actual, ref);
```

**Parameters:**

| Name | Type | Direction | Description |
| :--- | :--- | :---: | :--- |
| type | C type name | [in] | Type to compare as: any int type, char, bool, but not float or double |
| actual | `type` | [in] | Value from the code under test |
| ref | `type` | [in] | Value to compare against |

**Return Value:**

`bool`: `true` if the check passed, `false` if it failed

**Usage:**

Use this for types that have no marco of their own, such as `size_t`, `char`, or an enum. It passes if `(type)actual == (type)ref`. The comparison is signed or unsigned according to `type`. A failure is always recorded as `FAIL`.

Do not use this for `float` or `double`. The code compiles, but both lose their fractional part before they are compared, so 1.2 and 1.7 count as equal. Use `UtAssert_DoubleCmpAbs()`(insert link) instead. For pointers, use `UtAssert_ADDRESS_EQ()`.

**Example:**

```c
todo

```

---

#### `UtAssert_NEQ()`

Checks that a value does not equal a reference value, after converting both to a type you choose.

```c
#define UtAssert_NEQ(type, actual, ref);
```
-
**Parameters:**

| Name | Type | Direction | Description |
| :--- | :--- | :---: | :--- |
| type | C type name | [in] | Type to compare as: any int type, char, bool, but not float or double |
| actual | `type` | [in] | Value from the code under test |
| ref | `type` | [in] | Value to compare against |

**Return Value:**

`bool`: `true` if the check passed, `false` if it failed

**Usage:**

Use this for types that have no marco of their own, such as `size_t`, `char`, or an enum. It passes if `(type)actual != (type)ref`. The comparison is signed or unsigned according to `type`. A failure is always recorded as `FAIL`.

**Example:**

```c
todo

```

---

#### `UtAssert_LT()`

Checks that a value is less than a reference value, after converting both to a type you choose.

```c
#define UtAssert_LT(type, actual, ref);
```
-
**Parameters:**

| Name | Type | Direction | Description |
| :--- | :--- | :---: | :--- |
| type | C type name | [in] | Type to compare as: any int type, char, bool, but not float or double |
| actual | `type` | [in] | Value from the code under test |
| ref | `type` | [in] | Value to compare against |

**Return Value:**

`bool`: `true` if the check passed, `false` if it failed

**Usage:**

Use this for types that have no marco of their own, such as `size_t`, `char`, or an enum. It passes if `(type)actual < (type)ref`. The comparison is signed or unsigned according to `type`. A failure is always recorded as `FAIL`.

**Example:**

```c
todo

```

---

#### `UtAssert_GT()`

Checks that a value is greater than a reference value, after converting both to a type you choose.

```c
#define UtAssert_GT(type, actual, ref);
```
-
**Parameters:**

| Name | Type | Direction | Description |
| :--- | :--- | :---: | :--- |
| type | C type name | [in] | Type to compare as: any int type, char, bool, but not float or double |
| actual | `type` | [in] | Value from the code under test |
| ref | `type` | [in] | Value to compare against |

**Return Value:**

`bool`: `true` if the check passed, `false` if it failed

**Usage:**

Use this for types that have no marco of their own, such as `size_t`, `char`, or an enum. It passes if `(type)actual > (type)ref`. The comparison is signed or unsigned according to `type`. A failure is always recorded as `FAIL`.

**Example:**

```c
todo

```

---

#### `UtAssert_LTEQ()`

Checks that a value is less than or equal to a reference value, after converting both to a type you choose.

```c
#define UtAssert_LTEQ(type, actual, ref);
```
-
**Parameters:**

| Name | Type | Direction | Description |
| :--- | :--- | :---: | :--- |
| type | C type name | [in] | Type to compare as: any int type, char, bool, but not float or double |
| actual | `type` | [in] | Value from the code under test |
| ref | `type` | [in] | Value to compare against |

**Return Value:**

`bool`: `true` if the check passed, `false` if it failed

**Usage:**

Use this for types that have no marco of their own, such as `size_t`, `char`, or an enum. It passes if `(type)actual <= (type)ref`. The comparison is signed or unsigned according to `type`. A failure is always recorded as `FAIL`.

**Example:**

```c
todo

```

---

#### `UtAssert_GTEQ()`

Checks that a value is greater than or equal to a reference value, after converting both to a type you choose.

```c
#define UtAssert_GTEQ(type, actual, ref);
```
-
**Parameters:**

| Name | Type | Direction | Description |
| :--- | :--- | :---: | :--- |
| type | C type name | [in] | Type to compare as: any int type, char, bool, but not float or double |
| actual | `type` | [in] | Value from the code under test |
| ref | `type` | [in] | Value to compare against |

**Return Value:**

`bool`: `true` if the check passed, `false` if it failed

**Usage:**

Use this for types that have no marco of their own, such as `size_t`, `char`, or an enum. It passes if `(type)actual >= (type)ref`. The comparison is signed or unsigned according to `type`. A failure is always recorded as `FAIL`.

**Example:**

```c
todo

```

---

#### `UtAssert_INTVAL()`

Compares two integers, with the operator and the display format given by name.

```c
#define UtAssert_INTVAL(type, actual, op, ref, radix);
```

**Parameters:**

| Name | Type | Direction | Description |
| :--- | :--- | :---: | :--- |
| type | C type name | [in] | Type to compare as: any int type, char, bool, but not float or double |
| actual | `type` | [in] | Value from the code under test |
| op | UtAssert_Compare_* UtAssert_Compare_t Name | [in] | `EQ`, `NEQ`, `LT`, `GT`, `LTEQ`, `GTEQ`, `BITMASK_SET`, or `BITMASK_UNSET` |
| ref | `type` | [in] | Value to compare against |
| radix | UtAssert_Radix_* UtAssert_Radix_t name | [in] | `DEFAULT`, `BOOLEAN`, `OCTAL`, `DECIMAL`, or `HEX` |

**Return Value:**

`bool`: `true` if the check passes, `false` if it failed.

**Usage:**

Use this when you want values printed in hex, octal, or as `true` and `false`. With `DEFAULT`, values print in decimal, or hex if `type` contains `*`.

**Example:**

```c
todo
```

---

### Stubs in `utstubs.h`

#### `UT_KEY()`

Turns a function name into the key that indentifies its stub.

```c
#define UT_KEY(Func);
```

**Parameters:**

| Name | Type | Direction | Description |
| :--- | :--- | :---: | :--- |
| Func | function name | [in] | Name of the function the code under test calls, without quotes |

**Return Value:**

`UT_EntryKey_t`; the key, which is the address of the function.

**Usage:**

Most functions in this section take a key. The function must be declared, so include its header.

**Example:**

```c
todo
```

---

#### `UT_ResetState()`

Clears the settings and call count of one stub, or of all stubs.

```c
#define UT_ResetState(UT_EntryKey_t FuncKey);
```

**Parameters:**

| Name | Type | Direction | Description |
| :--- | :--- | :---: | :--- |
| FuncKey | UT_EntryKey_t | [in] | Stub to reset, from `UT_KEY()`, or 0 for all stubs |

**Return Value:**

*None*

**Usage:**

Call `UT_ResetState(0)` in the setup function of every test case. Otherwise settings and counts from one test case affects the next. It clears return values, data buffers, hooks, handlers, and counts.

**Example:**

```c
todo
```

---

#### `UT_SetDefaultReturnValue()`

Makes a stub return the same value on every call.

```c
void UT_SetDefaultReturnValue(UT_EntryKey_t FuncKey, UT_IntReturn_t Value);
```

| Name | Type | Direction | Description |
| :--- | :--- | :---: | :--- |
| FuncKey | UT_EntryKey_t | [in] | Stub to act on, from `UT_KEY()` |
| Value | Ut_IntReturn_t | [in] | Value to return, converted to the return type of the stub |

**Return Type:**

*None*

**Usage:**

Use this to make a dependency fail. It lasts until you reset the stub, clear the value, or set another one. If works for functions that return an integer type. A value from `UT_SetDeferredRetCode()`(insert link) or a hook is used in preference to it.

**Example:**

```c
todo
```

---

#### `UT_ClearDefaultReturnValue()`

Removes the value set by `UT_SetDefaultReturnValue()`(insert link)

```c
void UT_ClearDefaultReturnValue(UT_EntryKey_t FuncKey);
```

| Name | Type | Direction | Description |
| :--- | :--- | :---: | :--- |
| FuncKey | UT_EntryKey_t | [in] | Stub to act on, from `UT_KEY()` |

**Return Type:**

*None*

**Usage:**

Use this to let a stub succees again partway though a test case. Values from `UT_SetDeferredRetCode()`(insert link) are not affected.

**Example:**

```c
todo
```

---

### Stubs in `utgenstub.h`

---