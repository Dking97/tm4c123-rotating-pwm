#include <stdint.h>
#include "TM4C123GH6PM.h"

/*
 * TM4C123 four-channel rotating PWM test
 *
 * PWM outputs:
 *   PB6 = M0PWM0
 *   PB7 = M0PWM1
 *   PE4 = M0PWM4
 *   PE5 = M0PWM5
 *
 * ADC inputs:
 *   PE3 = AIN0 = speed slider
 *   PE2 = AIN1 = strength slider
 *
 * Assumes a 16 MHz system clock.
 */

#define PWM_LOAD_VALUE  999U
#define NUMBER_OF_STEPS 8U

static volatile uint32_t milliseconds = 0U;

/*
 * Eight-step rotating pattern.
 *
 * Values are percentages from 0 to 100.
 * Adjacent channels overlap at 70% to make rotation smoother.
 */
static const uint8_t rotation_pattern[NUMBER_OF_STEPS][4] =
{
    {100,   0,   0,   0},
    { 70,  70,   0,   0},
    {  0, 100,   0,   0},
    {  0,  70,  70,   0},
    {  0,   0, 100,   0},
    {  0,   0,  70,  70},
    {  0,   0,   0, 100},
    { 70,   0,   0,  70}
};

void SysTick_Handler(void)
{
    milliseconds++;
}

static void systick_init(void)
{
    /*
     * 16 MHz / 1000 = 16,000 counts per millisecond.
     */
    SysTick->LOAD = 16000U - 1U;
    SysTick->VAL  = 0U;

    /*
     * Bit 2: use processor clock
     * Bit 1: enable interrupt
     * Bit 0: enable SysTick
     */
    SysTick->CTRL = 0x07U;
}

static void adc_init(void)
{
    /*
     * Enable GPIO Port E and ADC0 clocks.
     */
    SYSCTL->RCGCGPIO |= (1U << 4);
    SYSCTL->RCGCADC  |= (1U << 0);

    /*
     * Wait for Port E and ADC0.
     */
    while ((SYSCTL->PRGPIO & (1U << 4)) == 0U)
    {
    }

    while ((SYSCTL->PRADC & (1U << 0)) == 0U)
    {
    }

    /*
     * PE2 = AIN1
     * PE3 = AIN0
     */
    GPIOE->DIR   &= ~0x0CU;
    GPIOE->AFSEL |=  0x0CU;
    GPIOE->DEN   &= ~0x0CU;
    GPIOE->AMSEL |=  0x0CU;

    /*
     * Disable sample sequencer 2 while configuring.
     */
    ADC0->ACTSS &= ~(1U << 2);

    /*
     * Sample sequencer 2 uses processor/software triggering.
     * EM2 field is bits 11:8. A value of zero means software trigger.
     */
    ADC0->EMUX &= ~(0xFU << 8);

    /*
     * SS2 sample 0 = AIN0, PE3, speed
     * SS2 sample 1 = AIN1, PE2, strength
     *
     * Each ADC channel number occupies four bits.
     */
    ADC0->SSMUX2 = (0U << 0) |
                   (1U << 4);

    /*
     * Mark sample 1 as the end of the sequence.
     *
     * END1 = bit 5
     * IE1  = bit 6
     */
    ADC0->SSCTL2 = (1U << 5) |
                   (1U << 6);

    /*
     * Re-enable sample sequencer 2.
     */
    ADC0->ACTSS |= (1U << 2);
}

static void adc_read_sliders(uint16_t *speed,
                             uint16_t *strength)
{
    /*
     * Clear any previous completion flag.
     */
    ADC0->ISC = (1U << 2);

    /*
     * Trigger sample sequencer 2.
     */
    ADC0->PSSI = (1U << 2);

    /*
     * Wait for conversion to finish.
     */
    while ((ADC0->RIS & (1U << 2)) == 0U)
    {
    }

    /*
     * ADC results are 12-bit values from 0 to 4095.
     */
    *speed    = (uint16_t)(ADC0->SSFIFO2 & 0x0FFFU);
    *strength = (uint16_t)(ADC0->SSFIFO2 & 0x0FFFU);

    /*
     * Clear completion flag.
     */
    ADC0->ISC = (1U << 2);
}

static void pwm_init(void)
{
    /*
     * Enable GPIO Port B, GPIO Port E, and PWM0.
     */
    SYSCTL->RCGCGPIO |= (1U << 1) | (1U << 4);
    SYSCTL->RCGCPWM  |= (1U << 0);

    while ((SYSCTL->PRGPIO & ((1U << 1) | (1U << 4))) !=
           ((1U << 1) | (1U << 4)))
    {
    }

    while ((SYSCTL->PRPWM & (1U << 0)) == 0U)
    {
    }

    /*
     * Divide the 16 MHz system clock by 16.
     *
     * PWM clock = 1 MHz.
     *
     * USEPWMDIV = RCC bit 20
     * PWMDIV = RCC bits 19:17
     * PWMDIV value 3 means divide by 16.
     */
    SYSCTL->RCC =
        (SYSCTL->RCC & ~(7U << 17)) |
        (1U << 20) |
        (3U << 17);

    /*
     * PB6 = M0PWM0
     * PB7 = M0PWM1
     */
    GPIOB->AFSEL |= 0xC0U;
    GPIOB->DEN   |= 0xC0U;
    GPIOB->AMSEL &= ~0xC0U;

    GPIOB->PCTL =
        (GPIOB->PCTL & ~0xFF000000U) |
        0x44000000U;

    /*
     * PE4 = M0PWM4
     * PE5 = M0PWM5
     *
     * Preserve PE2 and PE3 because they are ADC inputs.
     */
    GPIOE->AFSEL |= 0x30U;
    GPIOE->DEN   |= 0x30U;
    GPIOE->AMSEL &= ~0x30U;

    GPIOE->PCTL =
        (GPIOE->PCTL & ~0x00FF0000U) |
        0x00440000U;

    /*
     * PWM generator 0 controls PWM outputs 0 and 1.
     * PWM generator 2 controls PWM outputs 4 and 5.
     */
    PWM0->_0_CTL = 0U;
    PWM0->_2_CTL = 0U;

    /*
     * Down-count mode:
     * Set output high at LOAD.
     * Set output low when the counter reaches the comparator.
     */
    PWM0->_0_GENA = 0x0000008CU;
    PWM0->_0_GENB = 0x0000080CU;

    PWM0->_2_GENA = 0x0000008CU;
    PWM0->_2_GENB = 0x0000080CU;

    /*
     * 1 MHz / 1000 counts = 1 kHz PWM frequency.
     */
    PWM0->_0_LOAD = PWM_LOAD_VALUE;
    PWM0->_2_LOAD = PWM_LOAD_VALUE;

    /*
     * Start with all channels effectively off.
     */
    PWM0->_0_CMPA = PWM_LOAD_VALUE;
    PWM0->_0_CMPB = PWM_LOAD_VALUE;
    PWM0->_2_CMPA = PWM_LOAD_VALUE;
    PWM0->_2_CMPB = PWM_LOAD_VALUE;

    /*
     * Enable generators.
     */
    PWM0->_0_CTL |= 1U;
    PWM0->_2_CTL |= 1U;

    /*
     * Enable PWM outputs 0, 1, 4, and 5.
     */
    PWM0->ENABLE |= (1U << 0) |
                    (1U << 1) |
                    (1U << 4) |
                    (1U << 5);
}

static uint16_t duty_to_compare(uint16_t duty_per_thousand)
{
    uint32_t active_counts;

    if (duty_per_thousand == 0U)
    {
        return PWM_LOAD_VALUE;
    }

    if (duty_per_thousand >= 1000U)
    {
        return 0U;
    }

    active_counts =
        ((uint32_t)(PWM_LOAD_VALUE + 1U) *
         duty_per_thousand) / 1000U;

    return (uint16_t)((PWM_LOAD_VALUE + 1U) -
                      active_counts);
}

static void pwm_set_channels(uint16_t channel_1,
                             uint16_t channel_2,
                             uint16_t channel_3,
                             uint16_t channel_4)
{
    PWM0->_0_CMPA = duty_to_compare(channel_1);
    PWM0->_0_CMPB = duty_to_compare(channel_2);
    PWM0->_2_CMPA = duty_to_compare(channel_3);
    PWM0->_2_CMPB = duty_to_compare(channel_4);
}

int main(void)
{
    uint16_t speed_adc;
    uint16_t strength_adc;

    uint16_t strength_per_thousand;
    uint16_t channel_duty[4];

    uint32_t step_interval_ms;
    uint32_t last_step_time = 0U;
    uint8_t current_step = 0U;
    uint8_t channel;

    /*
     * Initialize hardware.
     */
    adc_init();
    pwm_init();
    systick_init();

    while (1)
    {
        adc_read_sliders(&speed_adc, &strength_adc);

        /*
         * Convert strength ADC reading:
         *
         * 0 to 4095 ADC
         * becomes
         * 0 to 1000 PWM units.
         */
        strength_per_thousand =
            (uint16_t)(((uint32_t)strength_adc * 1000U) /
                       4095U);

        /*
         * For initial MOSFET/coil testing, replace 1000 with 250
         * to limit maximum duty cycle to 25%.
         *
         * For LEDs, full range is safe.
         */
        /*
        strength_per_thousand =
            (uint16_t)(((uint32_t)strength_adc * 250U) /
                       4095U);
        */

        /*
         * Map speed slider to approximately:
         *
         * Slow end: 125 ms per step
         * Fast end:   5 ms per step
         *
         * One complete rotation contains eight steps.
         */
        step_interval_ms =
            125U -
            (((uint32_t)speed_adc * 120U) / 4095U);

        /*
         * Advance to the next rotation step when enough time
         * has elapsed.
         */
        if ((milliseconds - last_step_time) >= step_interval_ms)
        {
            last_step_time = milliseconds;

            current_step++;

            if (current_step >= NUMBER_OF_STEPS)
            {
                current_step = 0U;
            }
        }

        /*
         * Scale the pattern percentages by the strength slider.
         */
        for (channel = 0U; channel < 4U; channel++)
        {
            channel_duty[channel] =
                (uint16_t)(
                    ((uint32_t)rotation_pattern[current_step][channel] *
                     strength_per_thousand) /
                    100U
                );
        }

        pwm_set_channels(channel_duty[0],
                         channel_duty[1],
                         channel_duty[2],
                         channel_duty[3]);
    }
}