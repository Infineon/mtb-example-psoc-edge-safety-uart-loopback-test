/*******************************************************************************
* File Name        : uart_safety_test.c
*
* Description      : This is the source code for the Class-B safety test of
*                    the UART (SCB) peripheral, shared by the CM33 non-secure and
*                    CM55 projects.
*
* Related Document : See README.md
*
********************************************************************************
* (c) 2026, Infineon Technologies AG, or an affiliate of Infineon
* Technologies AG. All rights reserved.
* This software, associated documentation and materials ("Software") is
* owned by Infineon Technologies AG or one of its affiliates ("Infineon")
* and is protected by and subject to worldwide patent protection, worldwide
* copyright laws, and international treaty provisions. Therefore, you may use
* this Software only as provided in the license agreement accompanying the
* software package from which you obtained this Software. If no license
* agreement applies, then any use, reproduction, modification, translation, or
* compilation of this Software is prohibited without the express written
* permission of Infineon.
*
* Disclaimer: UNLESS OTHERWISE EXPRESSLY AGREED WITH INFINEON, THIS SOFTWARE
* IS PROVIDED AS-IS, WITH NO WARRANTY OF ANY KIND, EXPRESS OR IMPLIED,
* INCLUDING, BUT NOT LIMITED TO, ALL WARRANTIES OF NON-INFRINGEMENT OF
* THIRD-PARTY RIGHTS AND IMPLIED WARRANTIES SUCH AS WARRANTIES OF FITNESS FOR A
* SPECIFIC USE/PURPOSE OR MERCHANTABILITY.
* Infineon reserves the right to make changes to the Software without notice.
* You are responsible for properly designing, programming, and testing the
* functionality and safety of your intended application of the Software, as
* well as complying with any legal requirements related to its use. Infineon
* does not guarantee that the Software will be free from intrusion, data theft
* or loss, or other breaches ("Security Breaches"), and Infineon shall have
* no liability arising out of any Security Breaches. Unless otherwise
* explicitly approved by Infineon, the Software may not be used in any
* application where a failure of the Product or any consequences of the use
* thereof can reasonably be expected to result in personal injury.
*******************************************************************************/

/*******************************************************************************
* Header Files
*******************************************************************************/
#include <stdio.h>
#include "cybsp.h"
#include "SelfTest.h"
#include "uart_safety_test.h"

/*******************************************************************************
* Macros
*******************************************************************************/
/* Core name and expected CPUID part number */
#if defined(COMPONENT_CM55)
    #define CORE_TAG                "CM55"
    #define CORE_DESCRIPTION        "Arm Cortex-M55 (proj_cm55)"
    #define CORE_CPUID_PARTNO       (0xD22UL)
#else
    #define CORE_TAG                "CM33"
    #define CORE_DESCRIPTION        "Arm Cortex-M33 non-secure (proj_cm33_ns)"
    #define CORE_CPUID_PARTNO       (0xD21UL)
#endif

/* Prefix for UART messages */
#define LOG_TAG                     "[" CORE_TAG "] "

#define MAX_INDEX_VAL               (0xFFF0U)
#define BUFF_CLEAR_DELAY            (100U)
#define PRINT_DELAY_MS              (1000U)

/* Channels kept in bypass during the loopback test (all except the UART TX/RX
 * channels), so the other pins of the port keep working. */
#define SMARTIO_LOOPBACK_BYPASS_MASK (CYBSP_SMARTIO_UART_LOOPBACK_config.bypassMask)

/*******************************************************************************
* Data Types
*******************************************************************************/
/* Application state. Kept separate from the mtb-stl result codes. */
typedef enum
{
    APP_STATE_SELF_TEST,
    APP_STATE_RUN_APP,
    APP_STATE_HALTED
} app_state_t;

/*******************************************************************************
* Global Variables
*******************************************************************************/
static cy_stc_scb_uart_context_t CYBSP_DUT_UART_context;

/* Current state of the application */
static app_state_t app_state = APP_STATE_SELF_TEST;

/*******************************************************************************
* Function Prototypes
*******************************************************************************/
static void halt_on_init_error(void);
static void smartio_set_loopback(bool enable);
static uint8_t uart_self_test(void);
static void report_result(uint8_t status);
static void execute_application(void);

/*******************************************************************************
* Function Name: uart_safety_test_init
********************************************************************************
* Summary:
* Prints the configured core and checks it against the CPUID part number.
* Initializes the UART under test and the Smart I/O block that connects its TX
* and RX signals internally. The debug UART must be initialized before calling
* this function.
*
* Parameters:
*  none
*
* Return:
*  void
*
*******************************************************************************/
void uart_safety_test_init(void)
{
    uint32_t cpuid_partno = (SCB->CPUID & SCB_CPUID_PARTNO_Msk) >>
                            SCB_CPUID_PARTNO_Pos;

    /* \x1b[2J\x1b[;H - ANSI ESC sequence for clear screen. */
    printf("\x1b[2J\x1b[;H");

    printf("****************** "
           "Class-B: UART LOOPBACK SAFETY TEST "
           "****************** \r\n\n");

    printf("Self-tests running on : %s\r\n", CORE_DESCRIPTION);
    printf("CPUID part number     : 0x%03lX (%s)\r\n\n",
           (unsigned long)cpuid_partno,
           (CORE_CPUID_PARTNO == cpuid_partno) ? "verified" : "MISMATCH");

    /* Initialize the UART under test */
    if (CY_SCB_UART_SUCCESS != Cy_SCB_UART_Init(CYBSP_DUT_UART_HW,
                                                &CYBSP_DUT_UART_config,
                                                &CYBSP_DUT_UART_context))
    {
        halt_on_init_error();
    }

    Cy_SCB_UART_Enable(CYBSP_DUT_UART_HW);

    /* Configure the Smart I/O block */
    if (CY_SMARTIO_SUCCESS != Cy_SmartIO_Init(CYBSP_SMARTIO_UART_LOOPBACK_HW,
                                              &CYBSP_SMARTIO_UART_LOOPBACK_config))
    {
        halt_on_init_error();
    }

    /* Bypass all the Smart I/O channels for normal mode */
    smartio_set_loopback(false);
}

/*******************************************************************************
* Function Name: uart_safety_test_process
********************************************************************************
* Summary:
* Runs one step of the UART loopback self-test and reports the result. After
* the self-test passes, a function that mimics the user application is
* executed. On a failure, the error is reported and the self-test stops.
*
* Parameters:
*  none
*
* Return:
*  void
*
*******************************************************************************/
void uart_safety_test_process(void)
{
    switch (app_state)
    {
        case APP_STATE_SELF_TEST:
            report_result(uart_self_test());
            break;

        case APP_STATE_RUN_APP:
            /* Mimics the application executed after the self-test passes */
            execute_application();
            break;

        case APP_STATE_HALTED:
        default:
            /* Stop here after a self-test failure */
            break;
    }
}

/*******************************************************************************
* Function Name: report_result
********************************************************************************
* Summary:
*  Reports the mtb-stl result of one self-test step and updates the
*  application state.
*
* Parameters:
*  status : Result returned by the UART self-test
*
* Return:
*  void
*
*******************************************************************************/
static void report_result(uint8_t status)
{
    switch (status)
    {
        case PASS_STILL_TESTING_STATUS:
            break;

        case PASS_COMPLETE_STATUS:
            printf(LOG_TAG "UART SCB test: Passed\r\n");
            app_state = APP_STATE_RUN_APP;
            break;

        case ERROR_STATUS:
            printf(LOG_TAG "UART SCB test: error\r\n");
            app_state = APP_STATE_HALTED;
            break;

        case ERROR_UART_NOT_ENABLE:
            printf(LOG_TAG "UART SCB test: error, UART is not enabled\r\n");
            app_state = APP_STATE_HALTED;
            break;

        case ERROR_RX_NOT_EMPTY:
            printf(LOG_TAG "UART SCB test: error, UART RX is not empty\r\n");
            app_state = APP_STATE_HALTED;
            break;

        case ERROR_TX_NOT_EMPTY:
            printf(LOG_TAG "UART SCB test: error, UART TX is not empty\r\n");
            app_state = APP_STATE_HALTED;
            break;

        default:
            printf(LOG_TAG "UART SCB test: unexpected status %u\r\n",
                   (unsigned int)status);
            app_state = APP_STATE_HALTED;
            break;
    }
}

/*******************************************************************************
* Function Name: halt_on_init_error
********************************************************************************
* Summary:
*  Reports an initialization failure and stops program execution.
*
* Parameters:
*  none
*
* Return:
*  void
*
*******************************************************************************/
static void halt_on_init_error(void)
{
    printf(LOG_TAG "Error: UART self-test initialization fail\r\n");

    /* Disable all interrupts. */
    __disable_irq();

    CY_ASSERT(0);

    /* Infinite loop */
    while (true)
    {
    }
}

/*******************************************************************************
* Function Name: smartio_set_loopback
********************************************************************************
* Summary:
*  Switches the Smart I/O block between test mode (TX looped back to RX) and
*  normal mode (all channels bypassed), then flushes the UART FIFOs after the
*  routing change. Stops program execution if the bypass mask cannot be applied.
*
* Parameters:
*  enable : true to enable the loopback, false for normal mode
*
* Return:
*  void
*
*******************************************************************************/
static void smartio_set_loopback(bool enable)
{
    Cy_SmartIO_Disable(CYBSP_SMARTIO_UART_LOOPBACK_HW);
    if (CY_SMARTIO_SUCCESS != Cy_SmartIO_SetChBypass(CYBSP_SMARTIO_UART_LOOPBACK_HW,
                                                     enable ? SMARTIO_LOOPBACK_BYPASS_MASK :
                                                              CY_SMARTIO_CHANNEL_ALL))
    {
        halt_on_init_error();
    }
    Cy_SmartIO_Enable(CYBSP_SMARTIO_UART_LOOPBACK_HW);

    /* Need to clear buffer after MUX switch */
    Cy_SysLib_DelayUs(BUFF_CLEAR_DELAY);
    Cy_SCB_UART_ClearRxFifo(CYBSP_DUT_UART_HW);
    Cy_SCB_UART_ClearTxFifo(CYBSP_DUT_UART_HW);
}

/*******************************************************************************
* Function Name: uart_self_test
********************************************************************************
* Summary:
*  Enables the Smart I/O loopback, runs one step of the UART self-test, and
*  restores the normal (bypass) mode.
*
* Parameters:
*  none
*
* Return:
*  uint8_t : Result of the UART self-test step
*
*******************************************************************************/
static uint8_t uart_self_test(void)
{
    uint8_t ret;

    /* Turn on the loopback for test mode */
    smartio_set_loopback(true);

    /* Run UART self-test */
    ret = SelfTest_UART_SCB(CYBSP_DUT_UART_HW);

    /* Turn off the loopback for normal mode */
    smartio_set_loopback(false);

    return ret;
}

/*******************************************************************************
* Function Name: execute_application
********************************************************************************
* Summary:
*  Mimics a custom user application. Increments a count variable and prints it
*  on the UART terminal every second.
*
* Parameters:
*  none
*
* Return:
*  void
*
*******************************************************************************/
static void execute_application(void)
{
    static uint16_t count = 0U;

    printf(LOG_TAG "General application is being executed... count=%d\r\n",
           count);

    Cy_SysLib_Delay(PRINT_DELAY_MS);

    count++;
    if (count > MAX_INDEX_VAL)
    {
        count = 0U;
    }
}

/* [] END OF FILE */
