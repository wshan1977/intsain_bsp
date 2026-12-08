/*
 * L-100 BSP test shell
 *
 * Each command maps 1:1 to a test_xxx() item of L100_BSP_Checklist.xlsx.
 */

#ifndef TEST_SHELL_H_
#define TEST_SHELL_H_

typedef enum
{
    TEST_PASS = 0,
    TEST_FAIL,
    TEST_NOT_IMPLEMENTED,
} test_result_t;

typedef test_result_t (*test_func_t)(void);

void test_shell_task(void *param);

/* Test items (tests/test_xxx.c) */
test_result_t test_boot(void);
test_result_t test_rtos(void);

#endif /* TEST_SHELL_H_ */
