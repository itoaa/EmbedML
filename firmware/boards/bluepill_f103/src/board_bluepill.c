/**
 * Blue Pill (STM32F103C8, Cortex-M3) platform port.
 *
 * UART1: PA9 TX, PA10 RX @ 115200 8N1 (USB-TTL)
 * LED:   PC13 (active low)
 *
 * DEMO_SENSORS=1 (default): synthetic ESC-like signals for pipeline bring-up.
 * DEMO_SENSORS=0: placeholder ADC scaling on PA0..PA3 (wire your dividers).
 */
#include "esc_platform.h"

#include "stm32f1xx_hal.h"

#include <math.h>
#include <string.h>

#define FW_REV "0.2.0-bluepill"

static UART_HandleTypeDef huart1;
static ADC_HandleTypeDef hadc1;

#if !DEMO_SENSORS
static uint16_t adc_read_channel(uint32_t channel);
#endif

void SystemClock_Config(void);
void Error_Handler(void);

void esc_platform_init(void)
{
    GPIO_InitTypeDef gpio = {0};
    UART_HandleTypeDef *u = &huart1;

    HAL_Init();
    SystemClock_Config();

    __HAL_RCC_GPIOA_CLK_ENABLE();
    __HAL_RCC_GPIOC_CLK_ENABLE();
    __HAL_RCC_USART1_CLK_ENABLE();
    __HAL_RCC_ADC1_CLK_ENABLE();

    /* PC13 LED */
    gpio.Pin = GPIO_PIN_13;
    gpio.Mode = GPIO_MODE_OUTPUT_PP;
    gpio.Speed = GPIO_SPEED_FREQ_LOW;
    HAL_GPIO_Init(GPIOC, &gpio);
    HAL_GPIO_WritePin(GPIOC, GPIO_PIN_13, GPIO_PIN_SET); /* off */

    /* USART1 PA9 TX / PA10 RX */
    gpio.Pin = GPIO_PIN_9;
    gpio.Mode = GPIO_MODE_AF_PP;
    gpio.Speed = GPIO_SPEED_FREQ_HIGH;
    HAL_GPIO_Init(GPIOA, &gpio);

    gpio.Pin = GPIO_PIN_10;
    gpio.Mode = GPIO_MODE_INPUT;
    gpio.Pull = GPIO_NOPULL;
    HAL_GPIO_Init(GPIOA, &gpio);

    u->Instance = USART1;
    u->Init.BaudRate = 115200;
    u->Init.WordLength = UART_WORDLENGTH_8B;
    u->Init.StopBits = UART_STOPBITS_1;
    u->Init.Parity = UART_PARITY_NONE;
    u->Init.Mode = UART_MODE_TX_RX;
    u->Init.HwFlowCtl = UART_HWCONTROL_NONE;
    u->Init.OverSampling = UART_OVERSAMPLING_16;
    if (HAL_UART_Init(u) != HAL_OK) {
        Error_Handler();
    }

#if !DEMO_SENSORS
    /* PA0..PA3 analog */
    gpio.Pin = GPIO_PIN_0 | GPIO_PIN_1 | GPIO_PIN_2 | GPIO_PIN_3;
    gpio.Mode = GPIO_MODE_ANALOG;
    HAL_GPIO_Init(GPIOA, &gpio);

    hadc1.Instance = ADC1;
    hadc1.Init.ScanConvMode = ADC_SCAN_DISABLE;
    hadc1.Init.ContinuousConvMode = DISABLE;
    hadc1.Init.DiscontinuousConvMode = DISABLE;
    hadc1.Init.ExternalTrigConv = ADC_SOFTWARE_START;
    hadc1.Init.DataAlign = ADC_DATAALIGN_RIGHT;
    hadc1.Init.NbrOfConversion = 1;
    if (HAL_ADC_Init(&hadc1) != HAL_OK) {
        Error_Handler();
    }
#else
    (void)hadc1;
#endif
}

uint32_t esc_millis(void)
{
    return HAL_GetTick();
}

void esc_uart_write(const char *data, size_t len)
{
    if (!data || len == 0) {
        return;
    }
    (void)HAL_UART_Transmit(&huart1, (uint8_t *)data, (uint16_t)len, 100);
    /* activity blink */
    HAL_GPIO_TogglePin(GPIOC, GPIO_PIN_13);
}

const char *esc_device_id(void)
{
    return "esc-bluepill-01";
}

const char *esc_hw_rev(void)
{
    return "bluepill-f103";
}

const char *esc_fw_rev(void)
{
    return FW_REV;
}

#if DEMO_SENSORS
void esc_read_sensors(EscLogInputs *in)
{
    static uint32_t t0;
    float t;
    float wave;
    int phase;

    if (!in) {
        return;
    }
    if (t0 == 0u) {
        t0 = HAL_GetTick();
    }
    t = (float)(HAL_GetTick() - t0) * 0.001f;
    phase = ((int)(t * 2.f)) % 20; /* 10 s idle / 10 s load-ish cycle at 2 Hz index */
    wave = sinf(t * 6.2831853f * 0.5f);

    memset(in, 0, sizeof(*in));
    in->i_out_sensor = ESC_I_OUT_SENSOR_SHUNT;
    in->enable = true;
    in->dir = 1;
    in->i_out_valid = true;
    in->v_out_valid = true;
    in->i_in_valid = false;
    in->t_ambient_valid = false;
    in->fault = false;
    in->limit_active = false;

    /* ~ half the time "pedal down" so smart-log emits burst/delta */
    if (phase < 8) {
        in->setpoint = 0.9f + 0.05f * wave;
        in->duty = 0.55f + 0.15f * wave;
        in->i_out_a = 12.0f + 6.0f * wave;
        in->rpm = 1200.f + 400.f * wave;
    } else {
        in->setpoint = 0.0f;
        in->duty = 0.0f;
        in->i_out_a = 0.05f;
        in->rpm = 0.0f;
    }

    in->v_in_v = 12.4f - 0.02f * in->i_out_a;
    in->v_out_v = in->v_in_v * in->duty;
    in->t_mosfet_c = 28.0f + 0.6f * in->i_out_a + 0.05f * t;
    in->t_inductor_c = 26.0f + 0.4f * in->i_out_a + 0.03f * t;
}
#else
static uint16_t adc_read_channel(uint32_t channel)
{
    ADC_ChannelConfTypeDef cfg = {0};

    cfg.Channel = channel;
    cfg.Rank = ADC_REGULAR_RANK_1;
    cfg.SamplingTime = ADC_SAMPLETIME_55CYCLES_5;
    HAL_ADC_ConfigChannel(&hadc1, &cfg);
    HAL_ADC_Start(&hadc1);
    HAL_ADC_PollForConversion(&hadc1, 10);
    return (uint16_t)HAL_ADC_GetValue(&hadc1);
}

void esc_read_sensors(EscLogInputs *in)
{
    float vref = 3.3f;
    uint16_t raw0;
    uint16_t raw1;
    uint16_t raw2;
    uint16_t raw3;

    if (!in) {
        return;
    }
    memset(in, 0, sizeof(*in));

    raw0 = adc_read_channel(ADC_CHANNEL_0); /* PA0 V_in divider */
    raw1 = adc_read_channel(ADC_CHANNEL_1); /* PA1 I_out */
    raw2 = adc_read_channel(ADC_CHANNEL_2); /* PA2 T_mosfet */
    raw3 = adc_read_channel(ADC_CHANNEL_3); /* PA3 T_inductor */

    /* Placeholder scales — calibrate for your hardware */
    in->v_in_v = ((float)raw0 / 4095.f) * vref * 11.f; /* e.g. 10:1 + margin */
    in->i_out_a = (((float)raw1 / 4095.f) * vref - 1.65f) / 0.066f; /* example */
    in->t_mosfet_c = ((float)raw2 / 4095.f) * vref * 100.f; /* placeholder */
    in->t_inductor_c = ((float)raw3 / 4095.f) * vref * 100.f;

    in->duty = 0.f;      /* fill from TIM PWM when ESC control is integrated */
    in->rpm = 0.f;       /* fill from encoder/timer input capture */
    in->setpoint = 0.f;
    in->enable = true;
    in->dir = 1;
    in->i_out_sensor = ESC_I_OUT_SENSOR_SHUNT;
    in->i_out_valid = true;
    in->v_out_valid = false;
    in->i_in_valid = false;
    in->t_ambient_valid = false;
    in->fault = false;
    in->limit_active = false;
}
#endif

void SystemClock_Config(void)
{
    RCC_OscInitTypeDef osc = {0};
    RCC_ClkInitTypeDef clk = {0};

    osc.OscillatorType = RCC_OSCILLATORTYPE_HSE;
    osc.HSEState = RCC_HSE_ON;
    osc.HSEPredivValue = RCC_HSE_PREDIV_DIV1;
    osc.PLL.PLLState = RCC_PLL_ON;
    osc.PLL.PLLSource = RCC_PLLSOURCE_HSE;
    osc.PLL.PLLMUL = RCC_PLL_MUL9; /* 8 MHz * 9 = 72 MHz */
    if (HAL_RCC_OscConfig(&osc) != HAL_OK) {
        /* fall back to HSI PLL if no crystal */
        osc.OscillatorType = RCC_OSCILLATORTYPE_HSI;
        osc.HSIState = RCC_HSI_ON;
        osc.HSICalibrationValue = RCC_HSICALIBRATION_DEFAULT;
        osc.PLL.PLLState = RCC_PLL_ON;
        osc.PLL.PLLSource = RCC_PLLSOURCE_HSI_DIV2;
        osc.PLL.PLLMUL = RCC_PLL_MUL16; /* 8/2*16 = 64 MHz */
        if (HAL_RCC_OscConfig(&osc) != HAL_OK) {
            Error_Handler();
        }
    }

    clk.ClockType = RCC_CLOCKTYPE_HCLK | RCC_CLOCKTYPE_SYSCLK
        | RCC_CLOCKTYPE_PCLK1 | RCC_CLOCKTYPE_PCLK2;
    clk.SYSCLKSource = RCC_SYSCLKSOURCE_PLLCLK;
    clk.AHBCLKDivider = RCC_SYSCLK_DIV1;
    clk.APB1CLKDivider = RCC_HCLK_DIV2;
    clk.APB2CLKDivider = RCC_HCLK_DIV1;
    if (HAL_RCC_ClockConfig(&clk, FLASH_LATENCY_2) != HAL_OK) {
        Error_Handler();
    }
}

void Error_Handler(void)
{
    __disable_irq();
    while (1) {
        HAL_GPIO_TogglePin(GPIOC, GPIO_PIN_13);
        for (volatile uint32_t i = 0; i < 200000u; i++) {
        }
    }
}

void SysTick_Handler(void)
{
    HAL_IncTick();
}
