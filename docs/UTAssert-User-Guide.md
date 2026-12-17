# UT Assert User Guide

## Introduction

### Purpose

UTAssert is a unit and coverage testing framework for C unit tests in OSAL and other cFS components. It is for developers who write and maintain unit tests. UTAssert makes test outcomes clear and repeatable. It records pass, failure, and diagnostic information. This information helps developers find and correct regressions. UTAssert also standardizes test logic and result reports across components.

## How To Use UT Assert

Firstly, a unit test is registered with UT Assert with `UtTest_Add()`, which takes four arguments.
1. The unit test function
2. The unit test setup function
3. The unit test teardown function
4. The unit test name string

The unit test function must have a signature like `void Test_Name(void)`.

Register test cases in `UtTest_Setup()`, so declare `UtTest_Add()` in `UtTest_Setup()`.

See [Example 1](#example-1-a-simple-test-structure) to see an example of a simple unit test setup.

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

## API Reference

### Test Registration & Execution `uttest.h`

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
