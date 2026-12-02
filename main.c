/******************************************************************************
* File Name:   main.c
*
* Description: This is the source code for the MCU event generator 
*              (EVTGEN) trigger ADC conversion example for ModusToolbox.
*
* Related Document: See README.md
*
*
*******************************************************************************
* (c) 2024-2026, Infineon Technologies AG, or an affiliate of Infineon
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

/******************************************************************************
* Include header files
******************************************************************************/
#include "cy_pdl.h"
#include "cybsp.h"
#include "cy_retarget_io.h"
#include "mtb_hal.h"


/*******************************************************************************
* Macros
********************************************************************************/
/* SAR ADC number definition: 0 - SAR ADC 0; 1 - SAR ADC 1; 2 - SAR ADC 2 */
#define SAR_ADC_NUM             (0u)

/* ADC logical channel number definition */
#define ADC_LOGICAL_CHANNEL     (0u)

/* Assign the ADC interrupt number and priority */
#define ADC_IRQ_NUM             (NvicMux2_IRQn)
#define ADC_INTR_NUM            ((cy_sysint_int_src_t)((ADC_IRQ_NUM << CY_SYSINT_INTRSRC_MUXIRQ_SHIFT) | ADC_CH0_IRQ))
#define ADC_INTR_PRIORITY       (7u)

/* Event generator comparator structure number */
#if defined (CY_IP_M7CPUSS)
#define EVTGEN_COMP_STRUCT_NUM  (12u)
#define EVTGEN_COMP_CONFIG      EVTGEN_comp12_config
#else
#define EVTGEN_COMP_STRUCT_NUM  (0u)
#define EVTGEN_COMP_CONFIG      EVTGEN_comp0_config
#endif

/* Assign the EVTGEN interrupt number and priority */
#define EVTGEN_IRQ_NUM          (NvicMux3_IRQn)
#define EVTGEN_INTR_NUM         ((cy_sysint_int_src_t)((EVTGEN_IRQ_NUM << CY_SYSINT_INTRSRC_MUXIRQ_SHIFT) | EVTGEN_IRQ))
#define EVTGEN_INTR_PRIORITY    (7u)

/*******************************************************************************
* Function Prototypes
********************************************************************************/
/* Event generator interrupt handler */
void evtgen_isr (void);

/* ADC interrupt handler */
void adc_int_handler (void);

/*******************************************************************************
* Global Variables
********************************************************************************/
/* ADC interrupt configuration */
const cy_stc_sysint_t irq_cfg_sar =
{
    .intrSrc  = ADC_INTR_NUM,
    .intrPriority  = ADC_INTR_PRIORITY,
};

/* Event generator (EVTGEN) interrupt configuration */
const cy_stc_sysint_t irq_cfg_evtgen =
{
    .intrSrc  = EVTGEN_INTR_NUM,
    .intrPriority  = EVTGEN_INTR_PRIORITY,
};

/* ADC conversion complete flag */
volatile uint8_t adc_done_flag = 0;

/* ADC conversion result */
uint16_t adc_result;

/* For the Retarget -IO (Debug UART) usage */
static cy_stc_scb_uart_context_t    UART_context;          /** UART context */
static mtb_hal_uart_t               UART_hal_obj;          /** Debug UART HAL object */


/*******************************************************************************
* Function Definitions
*******************************************************************************/

/*******************************************************************************
* Function Name: main
********************************************************************************
* Summary:
* This is the main function. It does...
*    1. Initialize the UART block for uart logging.
*    2. Initialize the ADC and register ADC interrupt handler.
*    3. Initialize the event generator and comparator structure to trigger ADC conversion.
*    Do Forever loop:
*    4. Check if ADC conversion completes and print ADC result by UART.
*
* Parameters:
*  void
*
* Return:
*  int
*
*******************************************************************************/
int main(void)
{
    cy_rslt_t result;

    /* Initialize the device and board peripherals */
    result = cybsp_init() ;
    if (result != CY_RSLT_SUCCESS) 
    {
        CY_ASSERT(0);
    }

    /* Enable global interrupts */
    __enable_irq();

    /* Debug UART init */
    result = (cy_rslt_t)Cy_SCB_UART_Init(UART_HW, &UART_config, &UART_context);

    /* UART init failed. Stop program execution */
    if (result != CY_RSLT_SUCCESS)
    {
        CY_ASSERT(0);
    }

    Cy_SCB_UART_Enable(UART_HW);

    /* Setup the HAL UART */
    result = mtb_hal_uart_setup(&UART_hal_obj, &UART_hal_config, &UART_context, NULL);

    /* HAL UART init failed. Stop program execution */
    if (result != CY_RSLT_SUCCESS)
    {
        CY_ASSERT(0);
    }

    result = cy_retarget_io_init(&UART_hal_obj);

    /* HAL retarget_io init failed. Stop program execution */
    if (result != CY_RSLT_SUCCESS)
    {
        CY_ASSERT(0);
    }

    /* \x1b[2J\x1b[;H - ANSI ESC sequence for clear screen */
    printf("\x1b[2J\x1b[;H");
    printf("********************************************************************************\r\n");
    printf("Event generator trigger ADC conversion\r\n");
    printf("********************************************************************************\r\n");

    /* Initialize ADC */
    Cy_SAR2_Init(ADC_HW, &ADC_config);
    /* Set ADC group done interrupt */
    Cy_SAR2_Channel_SetInterruptMask(ADC_HW, ADC_LOGICAL_CHANNEL, CY_SAR2_INT_GRP_DONE);

    /* NOTE: Call below configuration when the trigger selection of ADC logical channel set to generic trigger input 0 - 4  */
    /* Get the generic trigger input number of the ADC logical channel */
    uint8_t chTriggerInputNum = ADC_channel_0_config.triggerSelection - CY_SAR2_TRIGGER_GENERIC0;
    /* Configure the SAR ADC generic trigger input */
    Cy_SAR2_SetGenericTriggerInput(PASS0_EPASS_MMIO, SAR_ADC_NUM, chTriggerInputNum, ADC_tr_sar_gen_in_0_TRIGGER_OUT&CY_TR_MASK);

    /* Register ADC interrupt handler and enable interrupt */
    Cy_SysInt_Init(&irq_cfg_sar, &adc_int_handler); 
    NVIC_ClearPendingIRQ(ADC_IRQ_NUM); 
    NVIC_EnableIRQ((IRQn_Type)ADC_IRQ_NUM);

    /* Register event generator interrupt handler and enable interrupt */
    Cy_SysInt_Init(&irq_cfg_evtgen, &evtgen_isr);
    Cy_EvtGen_ClearInterrupt(EVTGEN_HW, 0xFFu);
    NVIC_ClearPendingIRQ(EVTGEN_IRQ_NUM);
    NVIC_EnableIRQ((IRQn_Type)EVTGEN_IRQ_NUM);

    /* Initialize event generator */
    Cy_EvtGen_Init(EVTGEN_HW, &EVTGEN_config);
    /* Start event generator */
    Cy_EvtGen_Enable(EVTGEN_HW);
    /* Delay a bit and wait for the counter completed initialization */
    Cy_SysLib_DelayUs(625);
    /* Check if the ratio status is valid during hardware control ratio */
    if((CY_EVTGEN_RATIO_CONTROL_HW == EVTGEN_config.ratioControlMode) && (!Cy_EvtGen_GetRatioStatus(EVTGEN_HW)))
    {
        CY_ASSERT(0);
    }
    /* Check if the event generator counter status is valid */
    if(CY_EVTGEN_COUNTER_STATUS_VALID != Cy_EvtGen_GetCounterStatus(EVTGEN_HW))
    {
        CY_ASSERT(0);
    }
    /* Initialize the event generator comparator structure */
    Cy_EvtGen_InitStruct(EVTGEN_HW, EVTGEN_COMP_STRUCT_NUM, &EVTGEN_COMP_CONFIG);

    for (;;)
    {
        /* Check ADC conversion done flag */
        if(adc_done_flag != 0)
        {
            adc_done_flag = 0;
            /* Print out the ADC conversion result by UART */
            printf("ADC conversion complete, result: %d\r\n", adc_result);
        }
    }
}

/*******************************************************************************
* Function Name: evtgen_isr
********************************************************************************
* Summary:
* This is the interrupt handler function for the event generator interrupt 
* to update active comparator value.
*
* Parameters:
*  none
*
*******************************************************************************/
void evtgen_isr (void)
{
    /* Get active comparator interrupt status */
    if(Cy_EvtGen_GetStructInterrupt(EVTGEN_HW, EVTGEN_COMP_STRUCT_NUM))
    {
        /* Clear interrupt */
        Cy_EvtGen_ClearStructInterrupt(EVTGEN_HW, EVTGEN_COMP_STRUCT_NUM);
        /* Update active comparator value */
        Cy_EvtGen_UpdateActiveCompValue(EVTGEN_HW, EVTGEN_COMP_STRUCT_NUM, 
                                        EVTGEN_COMP_CONFIG.valueActiveComparator);
    }
}

/*******************************************************************************
* Function Name: adc_int_handler
********************************************************************************
* Summary:
* This is the interrupt handler function for the ADC interrupt.
*
* Parameters:
*  none
*
*******************************************************************************/
void adc_int_handler (void)
{
    uint32_t adc_status = 0;

    /* Get interrupt status */
    uint32_t intrSource = Cy_SAR2_Channel_GetInterruptStatusMasked(ADC_HW, ADC_LOGICAL_CHANNEL);
    if(CY_SAR2_INT_GRP_DONE == (intrSource & CY_SAR2_INT_GRP_DONE))
    {
        /* Get the ADC conversion result and status */
        adc_result = Cy_SAR2_Channel_GetResult(ADC_HW, ADC_LOGICAL_CHANNEL, &adc_status);
        if(CY_SAR2_STATUS_VALID == (adc_status & CY_SAR2_STATUS_VALID))
        {
            adc_done_flag = 1;
        }
        /* Clear interrupt source */
        Cy_SAR2_Channel_ClearInterrupt(ADC_HW, ADC_LOGICAL_CHANNEL, CY_SAR2_INT_GRP_DONE);
    }
}

/* [] END OF FILE */
