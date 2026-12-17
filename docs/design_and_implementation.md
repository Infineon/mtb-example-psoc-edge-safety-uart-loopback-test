[Click here](../README.md) to view the README.

## Design and implementation

This code example uses the dual-CPU three-project structure of all PSOC&trade; Edge E84 MCU applications. The CM33 core has two separate projects for the secure processing environment (SPE) and non-secure processing environment (NSPE). The three project folders are as follows:

**Table 1. Application projects**

Project | Description
--------|------------------------
*proj_cm33_s* | Project for CM33 secure processing environment (SPE)
*proj_cm33_ns* | Project for CM33 non-secure processing environment (NSPE)
*proj_cm55* | CM55 project

<br>

In this code example, at device reset, the secure boot process starts from the ROM boot with the secure enclave (SE) as the root of trust (RoT). From the secure enclave, the boot flow is passed on to the system CPU subsystem where the secure CM33 application starts. After all necessary secure configurations, the flow is passed on to the non-secure CM33 application. The secure project applies the device configuration (clocks, pins, Smart I/O, and clock dividers) from the *design.modus* file. The CM33 non-secure application then enables the CM55 core using the `Cy_SysEnableCM55()` function, and the project that runs the self-test initializes the UART under test and the Smart I/O block.

The UART self-test runs on one core only. The test code is in [uart_safety_test.c](../shared/source/uart_safety_test.c), shared by both projects, and the core is selected at build time with the `SAFETY_TEST_CORE` macro in [uart_safety_test.h](../shared/include/uart_safety_test.h). The core that does not run the test is put to DeepSleep mode.

**Table 2. Self-test core selection**

 `SAFETY_TEST_CORE` | CM33 non-secure CPU | CM55 CPU
 ------------------ | ------------------- | --------
 `SAFETY_TEST_CORE_CM33` (default) | Initializes the debug UART and runs the self-test | Enters DeepSleep mode
 `SAFETY_TEST_CORE_CM55` | Enters DeepSleep mode | Initializes the debug UART and runs the self-test

<br>

On the selected core, the retarget-io middleware is configured to use the debug UART, and the onboard KitProg3 acts as the USB-UART bridge to create the virtual COM port. The application prints a banner that shows the configured core and checks it against the CPUID part number (`verified` when it matches). The test result and application messages are prefixed with `[CM33]` or `[CM55]`.

The self-test uses the Class-B Safety Test Library (mtb-stl) and runs once after reset:

1. **Init:** Configure the UART under test (`CYBSP_DUT_UART`) and the Smart I/O block (`CYBSP_SMARTIO_UART_LOOPBACK`) that connects TX to RX inside the device.

2. **Run:** Enable the loopback and call `SelfTest_UART_SCB()`. It sends every byte from 0x00 to 0xFF and checks that the same byte is received.

3. **Release:** Disable the loopback and restore the Smart I/O configuration.

4. **Report:** On success, the terminal displays `UART SCB test: Passed`, and the application prints an incrementing counter every second. On failure, the terminal displays a `UART SCB test: error` line and the application stops.


### Resources and settings

The resources are configured in the code example's own *templates/TARGET_\<kit\>/config/design.modus* file for each kit. The application uses only the aliases listed in Table 3.

**Table 3. Application resources**

 Resource | Alias/object | Purpose
 :------- | :----------- | :------
 SCB (UART) | CYBSP_DEBUG_UART | Debug UART used by retarget-io for the terminal output
 SCB (UART) | CYBSP_DUT_UART | UART under test (115200 baud, 8N1)
 Peripheral clock | CYBSP_DUT_UART_CLK_DIV | Clock for the UART under test
 Smart I/O | CYBSP_SMARTIO_UART_LOOPBACK | Internal TX-to-RX loopback
 GPIO | CYBSP_DUT_UART_TX, CYBSP_DUT_UART_RX | Pins reserved for the UART under test

<br>

The loopback is entirely inside the device: the Smart I/O block routes the UART TX signal to the UART RX signal. The two pins are configured as high impedance or analog and carry no signal, but they are reserved for this test and cannot be used for other functions.

**Table 4. Resources per kit**

 Kit | UART under test | TX / RX pins | Smart I/O | Clock divider
 :-- | :-------------- | :----------- | :-------- | :------------
 KIT_PSE84_EVAL_EPC2, KIT_PSE84_EVAL_EPC4 | SCB11 | P17.3 / P17.2 | Port 17 | 8-bit divider 4 (PERI0 group 1)
 KIT_PSE84_AI | SCB11 | P17.3 / P17.2 | Port 17 | 8-bit divider 4 (PERI0 group 1)
 KIT_PSE84_HMI | SCB5 | P17.1 / P17.0 | Port 17 | 8-bit divider 3 (PERI0 group 1)
 KIT_PSE846_EVAL_EPC2 | SCB11 | P17.3 / P17.2 | Port 17 | 8-bit divider 4 (PERI0 group 1)

<br>

> **Note:** Once the SCB is configured as required by this code example, some of the alternate functions of the reserved pins on the board, such as the touch panel, camera, or UART2 signals, are not available.

### BSP default Smart I/O demo

On KIT_PSE84_EVAL_EPC2, KIT_PSE84_EVAL_EPC4, and KIT_PSE846_EVAL_EPC2, the BSP default configuration includes a Smart I/O PWM demo on port 11 (Smart I/O 11, the P11.3 `CYBSP_SMART_IO_OUTPUT` output, and the TCPWM block `CYBSP_SMARTIO_PWM`). This demo is disabled in this code example because it is not used and to avoid unused active resources. The `CYBSP_SMARTIO_PWM_CLK_DIV` and `CYBSP_SMART_IO_CLK_DIV` clock dividers are disabled as well. The aliases are kept so that BSP code that refers to them still builds.

<br>
