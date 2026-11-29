# PSOC&trade; Edge MCU: Machine learning – DEEPCRAFT&trade; deploy radar

This code example demonstrates how to deploy a machine learning (ML) model using DEEPCRAFT&trade; Studio to detect gestures captured by Infineon's XENSIV&trade; radar on the PSOC&trade; Edge MCU.

This example collects radar data from a XENSIV&trade; 60 GHz BGT60TR13C sensor, which is then sent to the ML model to detect specific gestures such as push or circle. It uses the *model.c/h* files generated from DEEPCRAFT&trade; Studio directly. Custom models based on the gesture detection project can be dropped into the project as they are.

> **Note:** This version of the code example supports only non-quantised models (float).

This code example has a three project structure: CM33 secure, CM33 non-secure, and CM55 projects. All three projects are programmed to the external QSPI flash and executed in Execute in Place (XIP) mode. Extended boot launches the CM33 secure project from a fixed location in the external flash, which then configures the protection settings and launches the CM33 non-secure application. Additionally, CM33 non-secure application enables CM55 CPU and launches the CM55 application.
> **Note:** KIT_PSE84_HMI programs all three projects to the external OSPI flash (instead of QSPI).

[View this README on GitHub.](https://github.com/Infineon/mtb-example-psoc-edge-ml-deepcraft-deploy-radar)

[Provide feedback on this code example.](https://yourvoice.infineon.com/jfe/form/SV_1NTns53sK2yiljn?Q_EED=eyJVbmlxdWUgRG9jIElkIjoiQ0UyNDIwMzEiLCJTcGVjIE51bWJlciI6IjAwMi00MjAzMSIsIkRvYyBUaXRsZSI6IlBTT0MmdHJhZGU7IEVkZ2UgTUNVOiBNYWNoaW5lIGxlYXJuaW5nIOKAkyBERUVQQ1JBRlQmdHJhZGU7IGRlcGxveSByYWRhciIsInJpZCI6InNhc2hpcmVraGEuc3VkYXJzYW5hbUBpbmZpbmVvbi5jb20iLCJEb2MgdmVyc2lvbiI6IjEuMy4wIiwiRG9jIExhbmd1YWdlIjoiRW5nbGlzaCIsIkRvYyBEaXZpc2lvbiI6Ik1DRCIsIkRvYyBCVSI6IklDVyIsIkRvYyBGYW1pbHkiOiJQU09DIn0=)

See the [Design and implementation](docs/design_and_implementation.md) for the functional description of this code example.


## Requirements

- [ModusToolbox&trade;](https://www.infineon.com/modustoolbox) v3.7 or later (tested with v3.8)
- Board support package (BSP) minimum required version for:
   - KIT_PSE84_AI: 1.0.0
- Programming language: C
- Associated parts: All [PSOC&trade; Edge E84 MCU](https://www.infineon.com/products/microcontroller/32-bit-psoc-arm-cortex/32-bit-psoc-edge-arm/psoc-edge-e84) parts


## Supported toolchains (make variable 'TOOLCHAIN')

- GNU Arm&reg; Embedded Compiler v14.2.1 (`GCC_ARM`) – Default value of `TOOLCHAIN`
- Arm&reg; Compiler v6.22 (`ARM`)
- LLVM Embedded Toolchain for Arm&reg; v19.1.5 (`LLVM_ARM`)

> **Notes:**
> - IAR is not supported by the TensorFlow Lite for Microcontrollers (TFLM) library.
> - This code example fails to build in RELEASE mode with the GCC_ARM toolchain v14.2.1 as it does not recognize some of the Helium instructions of the CMSIS-DSP library. This issue is not present in the ARM&reg; Compiler for Embedded (armclang).

## Supported kits (make variable 'TARGET')

- [PSOC&trade; Edge E84 AI Kit](https://www.infineon.com/KIT_PSE84_AI) (`KIT_PSE84_AI`) – Default value of `TARGET`
- [PSOC&trade; Edge E84 HMI Kit](https://www.infineon.com/KIT_PSE84_HMI) (`KIT_PSE84_HMI`)

## Hardware setup

This example uses the board's default configuration. See the kit user guide to ensure that the board is configured correctly.

## Software setup

See the [ModusToolbox&trade; tools package installation guide](https://www.infineon.com/ModusToolboxInstallguide) for information about installing and configuring the tools package.

Install a terminal emulator if you do not have one. Instructions in this document use [Tera Term](https://teratermproject.github.io/index-en.html).

This example requires no additional software or tools.


## Operation

See [Using the code example](docs/using_the_code_example.md) for instructions on creating a project, opening it in various supported IDEs, and performing tasks, such as building, programming, and debugging the application within the respective IDEs.

1. Connect the board to your PC using the provided USB cable through the KitProg3 USB connector

2. Open a terminal program and select the KitProg3 COM port. Set the serial port parameters to 8N1 and 115200 baud

3. After programming, the application starts automatically. Confirm that "DEEPCRAFT Radar Model Example" is displayed on the UART terminal

   **Figure 1. Terminal output on program startup**

   ![](images/terminal.png)

5. Place the kit at a distance of approximately 60 cms. Perform push or circle gestures and observe that the model detects and reports the correct activity. For proper detection, orient the sensor on the board in the same way in which it is trained. **Figure 2** and **Figure 3** show an example video on how to perform the gestures

   **Figure 2. Performing a push gesture**

   ![](images/push.gif)

   **Figure 3. Performing a circle gesture**

   ![](images/circle.gif)


   <br>

The code example can be updated to use any model from DEEPCRAFT&trade; Studio. For more information, see [Deploy model on PSOC&trade; 6 and PSOC&trade; Edge boards](https://developer.imagimob.com/deepcraft-studio/deployment/deploy-models-supported-boards/deploy-model-PSOC-6-PSOC-Edge). For details on generating, optimizing, and validating the model code using DEEPCRAFT&trade; Studio, see [Code generation for Infineon boards](https://developer.imagimob.com/deepcraft-studio/code-generation/code-gen-infineon-boards).

> **Note:** The radar model provided in this example is not production ready and is provided here for reference purpose only. You can develop your own models in DEEPCRAFT&trade; Studio and use this example to deploy them on PSOC&trade; Edge MCU by replacing the corresponding .c/.h files.

### DEEPCRAFT&trade; Ready Model

This code example supports the DEEPCRAFT&trade; Ready Model for gesture classification.

To deploy the Ready Model, generate its source code in DEEPCRAFT&trade; Studio and replace the included *model.c/h* files with the generated output. By default, the generated files are named *model.c* and *model.h*.

The generated C API uses the `IMAI_` prefix by default. This example runs one model at a time: `proj_cm55/main.c` includes one model header and calls that model's `IMAI_init()`, `IMAI_enqueue()`, and `IMAI_dequeue()` functions. Replacing *model.c/h* switches the active model. Running multiple models concurrently requires integrating each model's generated API and handling its inputs and outputs in the application; assigning different prefixes only prevents symbol-name conflicts and does not provide that integration.

The Ready Model uses the same radar data flow as this example: radar data is captured from the BGT60TR13C sensor and fed to the model through `IMAI_enqueue()`. After enough data is captured, `IMAI_dequeue()` returns the classification result, which is displayed on the UART terminal.

> **Note:** For the gesture Ready Model to work, update `load_presets()` in *proj_cm55/main.c* to use the corresponding `P1_*` constants from *proj_cm55/radar_settings.h* for the radar configuration fields. Also set `radar_configs.number_of_regs` to `P1_XENSIV_BGT60TRXX_CONF_NUM_REGS` and `radar_configs.register_list` to `register_list_p1`. The same header also provides P2 and P3 presets for presence detection, using low and high frame rates, respectively. To use either preset, select its matching `P2_*` or `P3_*` configuration constants, set `radar_configs.number_of_regs` to the corresponding `P2_XENSIV_BGT60TRXX_CONF_NUM_REGS` or `P3_XENSIV_BGT60TRXX_CONF_NUM_REGS`, and set `radar_configs.register_list` to `register_list_p2` or `register_list_p3`, respectively. Changing only the configuration constants leaves the sensor programmed with the register settings from the previously selected preset.

## Related resources

Resources  | Links
-----------|----------------------------------
Application notes  | [AN235935](https://www.infineon.com/AN235935) – Getting started with PSOC&trade; Edge E84 MCU on ModusToolbox&trade; software
Code examples  | [Using ModusToolbox&trade;](https://github.com/Infineon/Code-Examples-for-ModusToolbox-Software) on GitHub
Device documentation | [PSOC&trade; Edge MCU datasheets](https://www.infineon.com/products/microcontroller/32-bit-psoc-arm-cortex/32-bit-psoc-edge-arm#documents) <br> [PSOC&trade; Edge MCU reference manuals](https://www.infineon.com/products/microcontroller/32-bit-psoc-arm-cortex/32-bit-psoc-edge-arm#documents)
Development kits | Select your kits from the [Evaluation board finder](https://www.infineon.com/cms/en/design-support/finder-selection-tools/product-finder/evaluation-board)
Libraries  | [mtb-dsl-pse8xxgp](https://github.com/Infineon/mtb-dsl-pse8xxgp) – Device support library for PSE8XXGP
Tools  | [ModusToolbox&trade;](https://www.infineon.com/modustoolbox) – ModusToolbox&trade; software is a collection of easy-to-use libraries and tools enabling rapid development with Infineon MCUs for applications ranging from wireless and cloud-connected systems, edge AI/ML, embedded sense and control, to wired USB connectivity using PSOC&trade; Industrial/IoT MCUs, AIROC&trade; Wi-Fi and Bluetooth&reg; connectivity devices, XMC&trade; Industrial MCUs, and EZ-USB&trade;/EZ-PD&trade; wired connectivity controllers. ModusToolbox&trade; incorporates a comprehensive set of BSPs, HAL, libraries, configuration tools, and provides support for industry-standard IDEs to fast-track your embedded application development

<br>

## Other resources

Infineon provides a wealth of data at [www.infineon.com](https://www.infineon.com) to help you select the right device, and quickly and effectively integrate it into your design.


## Document history

Document title: *CE242031* – *PSOC&trade; Edge MCU: Machine learning – DEEPCRAFT&trade; deploy radar*

 Version | Description of change
 ------- | ---------------------
 1.0.0   | New code example
 1.1.0   | Modified CE structure
 1.2.0   | Added KIT_PSE84_HMI BSP support <br> Added support for different radar configuration presets
 1.3.0   | Minor README updates
<br>


All referenced product or service names and trademarks are the property of their respective owners.

The Bluetooth&reg; word mark and logos are registered trademarks owned by Bluetooth SIG, Inc., and any use of such marks by Infineon is under license.

PSOC&trade;, formerly known as PSoC&trade;, is a trademark of Infineon Technologies. Any references to PSoC&trade; in this document or others shall be deemed to refer to PSOC&trade;.

---------------------------------------------------------

(c) 2026, Infineon Technologies AG, or an affiliate of Infineon Technologies AG. All rights reserved.
This software, associated documentation and materials ("Software") is owned by Infineon Technologies AG or one of its affiliates ("Infineon") and is protected by and subject to worldwide patent protection, worldwide copyright laws, and international treaty provisions. Therefore, you may use this Software only as provided in the license agreement accompanying the software package from which you obtained this Software. If no license agreement applies, then any use, reproduction, modification, translation, or compilation of this Software is prohibited without the express written permission of Infineon.
<br>
Disclaimer: UNLESS OTHERWISE EXPRESSLY AGREED WITH INFINEON, THIS SOFTWARE IS PROVIDED AS-IS, WITH NO WARRANTY OF ANY KIND, EXPRESS OR IMPLIED, INCLUDING, BUT NOT LIMITED TO, ALL WARRANTIES OF NON-INFRINGEMENT OF THIRD-PARTY RIGHTS AND IMPLIED WARRANTIES SUCH AS WARRANTIES OF FITNESS FOR A SPECIFIC USE/PURPOSE OR MERCHANTABILITY. Infineon reserves the right to make changes to the Software without notice. You are responsible for properly designing, programming, and testing the functionality and safety of your intended application of the Software, as well as complying with any legal requirements related to its use. Infineon does not guarantee that the Software will be free from intrusion, data theft or loss, or other breaches ("Security Breaches"), and Infineon shall have no liability arising out of any Security Breaches. Unless otherwise explicitly approved by Infineon, the Software may not be used in any application where a failure of the Product or any consequences of the use thereof can reasonably be expected to result in personal injury.
