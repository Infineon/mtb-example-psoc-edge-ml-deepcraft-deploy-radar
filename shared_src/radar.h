/******************************************************************************
* File Name:   radar.h
*
* Description: This file implements the interface with the Radar sensor, as
*              well as the Radar GPIO ISR to feed the radar data processing block.
*
* Related Document: See README.md
*
*
********************************************************************************
* Copyright 2025, Cypress Semiconductor Corporation (an Infineon company) or
* an affiliate of Cypress Semiconductor Corporation.  All rights reserved.
*
* This software, including source code, documentation and related
* materials ("Software") is owned by Cypress Semiconductor Corporation
* or one of its affiliates ("Cypress") and is protected by and subject to
* worldwide patent protection (United States and foreign),
* United States copyright laws and international treaty provisions.
* Therefore, you may use this Software only as provided in the license
* agreement accompanying the software package from which you
* obtained this Software ("EULA").
* If no EULA applies, Cypress hereby grants you a personal, non-exclusive,
* non-transferable license to copy, modify, and compile the Software
* source code solely for use in connection with Cypress's
* integrated circuit products.  Any reproduction, modification, translation,
* compilation, or representation of this Software except as specified
* above is prohibited without the express written permission of Cypress.
*
* Disclaimer: THIS SOFTWARE IS PROVIDED AS-IS, WITH NO WARRANTY OF ANY KIND,
* EXPRESS OR IMPLIED, INCLUDING, BUT NOT LIMITED TO, NONINFRINGEMENT, IMPLIED
* WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE. Cypress
* reserves the right to make changes to the Software without notice. Cypress
* does not assume any liability arising out of the application or use of the
* Software or any product or circuit described in the Software. Cypress does
* not authorize its products for use in any products where a malfunction or
* failure of the Cypress product may reasonably be expected to result in
* significant property damage, injury or death ("High Risk Product"). By
* including Cypress's product in a High Risk Product, the manufacturer
* of such system or application assumes all risk of such use and in doing
* so agrees to indemnify Cypress against all liability.
*******************************************************************************/

#ifndef SHARED_SRC_RADAR_H_
#define SHARED_SRC_RADAR_H_

#include "xensiv_bgt60trxx_edge.h"
#include "xensiv_bgt60trxx_platform.h"
#include "model.h"

#define RING_BUFFER_SIZE 0x00010000 /* 64k samples */

/*******************************************************************************
* Types
*******************************************************************************/
typedef struct {
    xensiv_bgt60trxx_mtb_t bgt60_obj;
    uint16_t bgt60_buffer0[16384];
    uint16_t bgt60_buffer1[16384];
    float bgt60_send_buffer[RING_BUFFER_SIZE];
    bool have_data;
    int skipped_frames;
} dev_bgt60trxx_t;

__attribute__ ((section(".cy_socmem_data"), used)) static dev_bgt60trxx_t radar = {0}; 


/*******************************************************************************
* Function Prototypes
********************************************************************************/
cy_rslt_t radar_init(dev_bgt60trxx_t *radar);
cy_rslt_t radar_data_process(dev_bgt60trxx_t *radar);


#endif /* SHARED_SRC_RADAR_H_ */
