/******************************************************************************
* File Name:   radar.c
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
#include "cybsp.h"

#include "radar.h"
#include <stdio.h>
#include <stdlib.h>
#include <float.h>
#include "mtb_hal.h"
#include "cybsp.h"
#include "retarget_io_init.h"
#include "xensiv_bgt60trxx_mtb.h"
#include "xensiv_bgt60trxx_platform.h"
#include "radar_settings.h"
#include "cy_scb_spi.h"


/*******************************************************************************
* Macros
********************************************************************************/
/* These sizes and masks must be aligned. */
#define DEFAULT_FIFO_SETTING 6144

#define RING_BUFFER_MASK 0x0000FFFF
#define RING_BUFFER_MASK32 0x00007FFF /* Mask for 32-bits */
#define XENSIV_BGT60TRXX_SPI_BURST_MODE_CMD             (0xFF000000UL)  /* Write addr 7f<<1 | 0x01 */
#define XENSIV_BGT60TRXX_SPI_BURST_MODE_SADR_POS        (17U)
#define XENSIV_BGT60TRXX_SPI_BURST_MODE_RWB_POS         (16U)
#define XENSIV_BGT60TRXX_SPI_BURST_MODE_LEN_POS         (9U)


#define XENSIV_BGT60TRXX_IRQ_PRIORITY                   (1U) 
#define SPI_INTR_NUM            ((IRQn_Type) CYBSP_SPI_CONTROLLER_IRQ)
#define SPI_INTR_PRIORITY       (2U)


/*******************************************************************************
* Ringbuffer array
*******************************************************************************/
uint16_t bgt60_tensor_ring[ RING_BUFFER_SIZE ];  /* This is the size of the internal fifo. */
uint32_t* ring32;
int bgt60_ring_next_to_write = 0;
int bgt60_ring_next_to_read = 0;
int bgt60_ring_level=0;


cy_stc_scb_spi_context_t SPI_context;
mtb_hal_spi_t CYBSP_SPI_CONTROLLER_hal_obj;

cy_stc_sysint_t irq_cfg;

static volatile bool data_available = false;
/*******************************************************************************
* Preset configuration variables and structs.
*******************************************************************************/
struct xensiv_bgt60trxx_type
{
    uint32_t fifo_addr;
    uint16_t fifo_size;
    xensiv_bgt60trxx_device_t device;
};

struct radar_config radar_configs;

enum spi_state {
    NONE = 0,
    IDLE,
    BURST_PENDING,
    FIFO_READ_PENDING,
    FIFO_READ_DONE
};

enum spi_state sp_state = IDLE;

static void load_presets(void);
static void spi_set_data_width(CySCB_Type* base, uint32_t data_width);

/*******************************************************************************
* Function Name: mSPI_Interrupt
********************************************************************************
* Summary:
*   SPI_Interrupt
* Parameters:
*   
* Return:
*   
*******************************************************************************/
void mSPI_Interrupt(void)
{
    Cy_SCB_SPI_Interrupt(CYBSP_SPI_CONTROLLER_HW, &SPI_context);
}


/*******************************************************************************
* Function Name: xensiv_bgt60trxx_interrupt_handler
********************************************************************************
* Summary:
* This is the interrupt handler to react on sensor indicating the availability
* of new data
*    1. Triggers the radar data manager for buffering radar data into software buffer.
*
* Parameters:
*  void
*
* Return:
*  none
*
*******************************************************************************/
void xensiv_bgt60trxx_interrupt_handler(void)
{
    data_available = true;
    Cy_GPIO_ClearInterrupt(CYBSP_RADAR_INT_PORT, CYBSP_RADAR_INT_NUM);
    NVIC_ClearPendingIRQ(irq_cfg.intrSrc);

}


/*******************************************************************************
* Function Name: radar_data_process
********************************************************************************
* Summary:
* This function processes the radar sensor data and feeds the data to DEEPCRAFT
* pre-processor model and returns the results.
*
* Parameters:
*  void
*
* Return:
*  CY_RSLT_SUCCESS if successful, otherwise an error code indicating failure.
*
*******************************************************************************/
cy_rslt_t radar_data_process(dev_bgt60trxx_t *radar)
{
        const char* class_map[] = IMAI_DATA_OUT_SYMBOLS;
        int a;
        int words_a_24;
        int fifo_size_32;
        int imai_result_enqueue;
        float model_out[IMAI_DATA_OUT_COUNT];

        xensiv_bgt60trxx_t* p_device = &radar->bgt60_obj.dev;

        void* iface = p_device->iface;
        xensiv_bgt60trxx_mtb_iface_t* mtb_iface = iface;

        /* Check if SPI transfer is active. If it is active then skip everything. */
        if (0UL != (CY_SCB_SPI_TRANSFER_ACTIVE &
                    Cy_SCB_SPI_GetTransferStatus(mtb_iface->scb_inst, mtb_iface->spi)))
        {
            return 1;
        }

        switch (sp_state)
        {
            case IDLE:
                a = Cy_GPIO_Read(CYBSP_RADAR_INT_PORT,CYBSP_RADAR_INT_NUM);
                if ( a )
                {
                    /* Make Chip select */
                    xensiv_bgt60trxx_platform_spi_cs_set(iface, false);

                    /* Read current fifo state */
                    uint32_t* head = (uint32_t*)radar->bgt60_buffer0;
                    const xensiv_bgt60trxx_mtb_iface_t* mtb_iface = iface;

                    *head = XENSIV_BGT60TRXX_SPI_BURST_MODE_CMD |
                            (p_device->type->fifo_addr << XENSIV_BGT60TRXX_SPI_BURST_MODE_SADR_POS) |   /* Addr 0x60.. */
                            (0 << XENSIV_BGT60TRXX_SPI_BURST_MODE_RWB_POS) |    /* Read mode */
                            (0 << XENSIV_BGT60TRXX_SPI_BURST_MODE_LEN_POS);     /* Read until termination. */

                    /* Ensure correct byte order for sending the command */
                    *head = xensiv_bgt60trxx_platform_word_reverse(*head);

                    spi_set_data_width(mtb_iface->scb_inst, 8U);
                    Cy_SCB_SetByteMode(mtb_iface->scb_inst, true);

                    Cy_SCB_SPI_Transfer(mtb_iface->scb_inst, (uint8_t*)radar->bgt60_buffer0,
                                                                      (uint8_t*)radar->bgt60_buffer1, /* Can be set to NULL, Recieved data is discarded. */
                                                                      4,
                                                                      mtb_iface->spi);

                    sp_state = BURST_PENDING;
                }
                break;

            case BURST_PENDING:

                words_a_24 = radar_configs.fifo_int_level & 0xFFFFFFC0;

                spi_set_data_width(mtb_iface->scb_inst, 12U);

                Cy_SCB_SetByteMode(mtb_iface->scb_inst, false);


                Cy_SCB_SPI_Transfer(mtb_iface->scb_inst,
                                                (uint8_t*)radar->bgt60_buffer0, /* Can be set to NULL, Recieved data is discarded. */
                                                (uint8_t*)radar->bgt60_buffer1,
                                                words_a_24,
                                                mtb_iface->spi);

            /* At this point it might be a good idea to check if there is another interrupt from the radar pending. */
            /* If there is it should be possible to swap buffers and issue a second read of data. */
            /* In this state the radar burst mode is still active. */
                sp_state = FIFO_READ_PENDING;
                break;

            case FIFO_READ_PENDING:
                /* Clear the Chip Select. Done when the next polling allows for it. */
                xensiv_bgt60trxx_platform_spi_cs_set(iface, true);
                sp_state = FIFO_READ_DONE;
                break;

            case FIFO_READ_DONE:
                sp_state = IDLE;
                break;

            default:
                break;
        }

        
        if(sp_state == FIFO_READ_DONE)
        {
            radar->have_data = false;

    /*********************************************************************************
    **  Data copying is now made as a 32-bit data copying to reduce the number of
    **  clock cycles needed.
    */
            ring32 = (uint32_t*)bgt60_tensor_ring; /* This will point to a 32k buffer. */
            fifo_size_32 = radar_configs.fifo_int_level>>1;

            for ( int x = 0; x<fifo_size_32; x++ )
            {
                ring32[bgt60_ring_next_to_write] = ((uint32_t*)(radar->bgt60_buffer1))[x]; /* radar->full_buffer[x]; */
                bgt60_ring_level+=2;        /* Copying 2 samples at a time. */
                bgt60_ring_next_to_write++;
                bgt60_ring_next_to_write&=RING_BUFFER_MASK32;
            }

            int t=0;
            while ( bgt60_ring_level >= radar_configs.num_samples_per_frame )
            {
                for ( int i=0; i < radar_configs.num_samples_per_frame; i+=1 )
                {
                    (radar->bgt60_send_buffer)[t] = ((int16_t*)bgt60_tensor_ring)[bgt60_ring_next_to_read]*(1.0f);
                    t++;
                    bgt60_ring_level-=1;
                    bgt60_ring_next_to_read++;
                    bgt60_ring_next_to_read&=RING_BUFFER_MASK;
                }

                t = 0;

                /* Move cursor home */
                printf("\033[H");
                printf("DEEPCRAFT Radar Model Example\r\n\n");

                imai_result_enqueue = IMAI_enqueue(radar->bgt60_send_buffer);
                if (IMAI_RET_SUCCESS != imai_result_enqueue)
                {
                    CY_ASSERT(0);
                }
                if (xensiv_bgt60trxx_start_frame(&radar->bgt60_obj.dev, false) != XENSIV_BGT60TRXX_STATUS_OK)
                {

                }
                int imai_result = IMAI_dequeue(model_out);
                if (xensiv_bgt60trxx_start_frame(&radar->bgt60_obj.dev, true) != XENSIV_BGT60TRXX_STATUS_OK)
                {

                }
                int16_t best_label = 0;
                float max_score = -1000.0f;

                switch (imai_result)
                {
                    case IMAI_RET_SUCCESS:
                        for (uint8_t i = 0; i < IMAI_DATA_OUT_COUNT; i++)
                        {
                            printf("label: %-10s: score: %.2f\r\n", class_map[i], model_out[i]);
                            if (model_out[i] > max_score)
                            {
                                max_score = model_out[i];
                                best_label = i;
                            }
                        }
                        printf("\r\n");
                        printf("Output: %-30s\r\n", class_map[best_label]);
                        break;
                    case IMAI_RET_NODATA:
                        break;
                    case IMAI_RET_ERROR:
                        /* Something went wrong, stop the program */
                        printf("Unable to perform inference. Unknown error occurred.\n");
                        break;
                    }

            }

    }
    return 0;
}
    


/*******************************************************************************
* Function Name: radar_init
********************************************************************************
* Summary:
* This function configures the SPI interface, initializes radar and interrupt
* service routine to indicate the availability of radar data.
*
* Parameters:
*  void
*
* Return:
*  Success or error
*
*******************************************************************************/
cy_rslt_t radar_init(dev_bgt60trxx_t *radar)
{
    cy_rslt_t result;

    result = Cy_SCB_SPI_Init(CYBSP_SPI_CONTROLLER_HW, &CYBSP_SPI_CONTROLLER_config, &SPI_context);
    if (result != CY_RSLT_SUCCESS)
    {
        CY_ASSERT(0);
    }

    
    if (result == CY_RSLT_SUCCESS)
    {
        cy_stc_sysint_t spiIntrConfig =
        {
            .intrSrc      = SPI_INTR_NUM,
            .intrPriority = SPI_INTR_PRIORITY,
        };

        Cy_SysInt_Init(&spiIntrConfig, &mSPI_Interrupt);
        NVIC_EnableIRQ(SPI_INTR_NUM);

        /* Set active target select to line 0 */
        Cy_SCB_SPI_SetActiveSlaveSelect(CYBSP_SPI_CONTROLLER_HW, CY_SCB_SPI_SLAVE_SELECT1);
        /* Enable SPI Controller block. */
        Cy_SCB_SPI_Enable(CYBSP_SPI_CONTROLLER_HW);
    }


    if (CY_RSLT_SUCCESS != result)
    {
        CY_ASSERT(0);
    }

    load_presets();


    radar->have_data = false;
    radar->skipped_frames = 0;
    
    /* Enable the RADAR. */
    radar->bgt60_obj.iface.scb_inst = CYBSP_SPI_CONTROLLER_HW;
    radar->bgt60_obj.iface.spi = &SPI_context;
    radar->bgt60_obj.iface.sel_port = CYBSP_RSPI_CS_PORT;
    radar->bgt60_obj.iface.sel_pin = CYBSP_RSPI_CS_PIN;
    radar->bgt60_obj.iface.rst_port = CYBSP_RADAR_RESET_PORT;
    radar->bgt60_obj.iface.rst_pin = CYBSP_RADAR_RESET_PIN;
    radar->bgt60_obj.iface.irq_port = CYBSP_RADAR_INT_PORT;
    radar->bgt60_obj.iface.irq_pin = CYBSP_RADAR_INT_PIN;
    radar->bgt60_obj.iface.irq_num = CYBSP_RADAR_INT_IRQ;


    /* Reduce drive strength to improve EMI */
    Cy_GPIO_SetSlewRate(CYBSP_RSPI_MOSI_PORT, CYBSP_RSPI_MOSI_PIN, CY_GPIO_SLEW_FAST);
    Cy_GPIO_SetDriveSel(CYBSP_RSPI_MOSI_PORT, CYBSP_RSPI_MOSI_PIN, CY_GPIO_DRIVE_1_8);
    Cy_GPIO_SetSlewRate(CYBSP_RSPI_CLK_PORT, CYBSP_RSPI_CLK_PIN, CY_GPIO_SLEW_FAST);
    Cy_GPIO_SetDriveSel(CYBSP_RSPI_CLK_PORT, CYBSP_RSPI_CLK_PIN, CY_GPIO_DRIVE_1_8);

    irq_cfg.intrSrc = (IRQn_Type)radar->bgt60_obj.iface.irq_num;
    irq_cfg.intrPriority = XENSIV_BGT60TRXX_IRQ_PRIORITY;

    result = xensiv_bgt60trxx_mtb_init(&radar->bgt60_obj, radar_configs.register_list, radar_configs.number_of_regs);
    CY_ASSERT(result == CY_RSLT_SUCCESS);

    /*Initialization uses preset 0*/
    result = xensiv_bgt60trxx_mtb_interrupt_init(&radar->bgt60_obj, radar_configs.num_samples_per_frame);
    CY_ASSERT(result == CY_RSLT_SUCCESS);

    Cy_SysInt_Init(&irq_cfg, xensiv_bgt60trxx_interrupt_handler);

    NVIC_ClearPendingIRQ(irq_cfg.intrSrc);
    NVIC_EnableIRQ(irq_cfg.intrSrc);

    Cy_GPIO_ClearInterrupt(CYBSP_RADAR_INT_PORT, CYBSP_RADAR_INT_NUM);
    NVIC_ClearPendingIRQ(irq_cfg.intrSrc);

    Cy_SysLib_Delay(1000);

    if (result != CY_RSLT_SUCCESS)
    {
        printf("ERROR: xensiv_bgt60trxx_mtb_init failed\n");
        return false;
    }
  
    if (result == CY_RSLT_SUCCESS)
    {
        xensiv_bgt60trxx_set_fifo_limit(&radar->bgt60_obj.dev, radar_configs.fifo_int_level);
    }
    printf("Radar: Initialized device.\r\n");

    if (xensiv_bgt60trxx_soft_reset(&radar->bgt60_obj.dev, XENSIV_BGT60TRXX_RESET_FIFO) != XENSIV_BGT60TRXX_STATUS_OK)
    {
        printf("Fifo reset error error.\r\n");
    }

    /* Reset the local fifo. */
    bgt60_ring_next_to_write = 0;
    bgt60_ring_next_to_read = 0;
    bgt60_ring_level=0;

    radar->have_data = false;
    if (xensiv_bgt60trxx_start_frame(&radar->bgt60_obj.dev, true) != XENSIV_BGT60TRXX_STATUS_OK)
    {
        printf("Start frame error.\r\n");
    }

    return CY_RSLT_SUCCESS;

}
/*******************************************************************************
 * Platform functions implementation
 ******************************************************************************/
static void spi_set_data_width(CySCB_Type* base, uint32_t data_width)
{
    CY_ASSERT(CY_SCB_SPI_IS_DATA_WIDTH_VALID(data_width));

    CY_REG32_CLR_SET(SCB_TX_CTRL(base),
                     SCB_TX_CTRL_DATA_WIDTH,
                     (uint32_t)data_width - 1U);
    CY_REG32_CLR_SET(SCB_RX_CTRL(base),
                     SCB_RX_CTRL_DATA_WIDTH,
                     (uint32_t)data_width - 1U);
}

/*******************************************************************************
* Summary:
*   This just loads preset from header file constants to enable selection of
*   various radar presets.
* See radar_settings.h for information of the sources of radar settings.
*
*******************************************************************************/
static void load_presets()
{
    radar_configs.start_freq =            P0_XENSIV_BGT60TRXX_CONF_START_FREQ_HZ;
    radar_configs.end_freq =              P0_XENSIV_BGT60TRXX_CONF_END_FREQ_HZ;
    radar_configs.samples_per_chirp =     P0_XENSIV_BGT60TRXX_CONF_NUM_SAMPLES_PER_CHIRP;
    radar_configs.chirps_per_frame =      P0_XENSIV_BGT60TRXX_CONF_NUM_CHIRPS_PER_FRAME;
    radar_configs.rx_antennas =           P0_XENSIV_BGT60TRXX_CONF_NUM_RX_ANTENNAS;
    radar_configs.tx_antennas =           P0_XENSIV_BGT60TRXX_CONF_NUM_TX_ANTENNAS;
    radar_configs.sample_rate =           P0_XENSIV_BGT60TRXX_CONF_SAMPLE_RATE;
    radar_configs.chirp_repetition_time = P0_XENSIV_BGT60TRXX_CONF_CHIRP_REPETITION_TIME_S;
    radar_configs.frame_repetition_time = P0_XENSIV_BGT60TRXX_CONF_FRAME_REPETITION_TIME_S;

    radar_configs.frame_rate = (int)(0.5 + 1.0/radar_configs.frame_repetition_time);
    radar_configs.num_samples_per_frame =
            radar_configs.samples_per_chirp *
            radar_configs.chirps_per_frame *
            radar_configs.rx_antennas;

    radar_configs.fifo_int_level = DEFAULT_FIFO_SETTING; /* This will equal 75% of the fifo. 12288 samples */

    radar_configs.number_of_regs = P0_XENSIV_BGT60TRXX_CONF_NUM_REGS;
    radar_configs.register_list = register_list_p0;

}