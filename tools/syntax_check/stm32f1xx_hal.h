/*
 * stm32f1xx_hal.h -- HAL 桩头文件（仅宿主机语法检查用，编译进 Keil 工程）。
 * 覆盖本项目用到的 HAL API 面，值与真实 HAL 一致。
 * 用法（git bash / Linux）：
 *   gcc -fsyntax-only -Wall -Wextra -I tools/syntax_check -I BSP -I usart -I app
 *       Core/Src/main.c 以及 BSP usart app 各目录下的全部 .c 文件
 */
#ifndef STM32F1XX_HAL_STUB_H
#define STM32F1XX_HAL_STUB_H

#include <stdint.h>
#include <stddef.h>

/* ---------------- 基础类型 ---------------- */
typedef enum { HAL_OK = 0, HAL_ERROR = 1, HAL_BUSY = 2, HAL_TIMEOUT = 3 } HAL_StatusTypeDef;

#define DISABLE 0U
#define ENABLE  1U

typedef struct { uint32_t CR; uint32_t SR; uint32_t DR; uint32_t CCR; } I2C_TypeDef;
typedef struct { uint32_t CR1; uint32_t CR2; uint32_t SR; uint32_t DR; } SPI_TypeDef;
typedef struct { uint32_t SR; uint32_t CR1; uint32_t CR2; uint32_t DR; } ADC_TypeDef;
typedef struct { uint32_t SR; uint32_t DR; uint32_t BRR; uint32_t CR1; } USART_TypeDef;
typedef struct {
    uint32_t CRH, CRL, PRLH, PRLL, DIVH, DIVL, CNTH, CNTL, ALRH, ALRL;
} RTC_TypeDef;

/* RTC_CRL 位（bsp_rtc.c 直接操作寄存器用） */
#define RTC_CRL_RSF    0x0008U
#define RTC_CRL_CNF    0x0010U
#define RTC_CRL_RTOFF  0x0020U

#define GPIOA ((GPIO_TypeDef *)0x40010800UL)
#define GPIOB ((GPIO_TypeDef *)0x40010C00UL)
#define GPIOC ((GPIO_TypeDef *)0x40011000UL)
#define I2C1  ((I2C_TypeDef *)0x40005400UL)
#define SPI1  ((SPI_TypeDef *)0x40013000UL)
#define ADC1  ((ADC_TypeDef *)0x40012400UL)
#define USART1 ((USART_TypeDef *)0x40013800UL)
#define RTC   ((RTC_TypeDef *)0x40002800UL)

typedef struct {
    volatile uint32_t CRL, CRH, IDR, ODR, BSRR, BRR, LCKR;
} GPIO_TypeDef;

/* ---------------- GPIO ---------------- */
#define GPIO_PIN_0  0x0001U
#define GPIO_PIN_1  0x0002U
#define GPIO_PIN_2  0x0004U
#define GPIO_PIN_3  0x0008U
#define GPIO_PIN_4  0x0010U
#define GPIO_PIN_5  0x0020U
#define GPIO_PIN_6  0x0040U
#define GPIO_PIN_7  0x0080U
#define GPIO_PIN_8  0x0100U
#define GPIO_PIN_9  0x0200U
#define GPIO_PIN_10 0x0400U
#define GPIO_PIN_11 0x0800U
#define GPIO_PIN_12 0x1000U
#define GPIO_PIN_13 0x2000U
#define GPIO_PIN_14 0x4000U
#define GPIO_PIN_15 0x8000U

typedef enum { GPIO_PIN_RESET = 0, GPIO_PIN_SET = 1 } GPIO_PinState;
typedef enum {
    GPIO_MODE_INPUT = 0x00U,
    GPIO_MODE_OUTPUT_PP = 0x01U,
    GPIO_MODE_OUTPUT_OD = 0x02U,
    GPIO_MODE_AF_PP = 0x03U,
    GPIO_MODE_AF_OD = 0x04U,
    GPIO_MODE_ANALOG = 0x05U
} GPIOMode_TypeDef;
typedef enum { GPIO_NOPULL = 0, GPIO_PULLUP = 1, GPIO_PULLDOWN = 2 } GPIOPuPd_TypeDef;
typedef enum { GPIO_SPEED_FREQ_LOW = 0, GPIO_SPEED_FREQ_MEDIUM = 1,
               GPIO_SPEED_FREQ_HIGH = 2 } GPIOSpeed_TypeDef;

typedef struct {
    uint32_t Pin;
    GPIOMode_TypeDef Mode;
    GPIOSpeed_TypeDef Speed;
    GPIOPuPd_TypeDef Pull;
} GPIO_InitTypeDef;

static inline void HAL_GPIO_Init(GPIO_TypeDef *p, const GPIO_InitTypeDef *g) { (void)p; (void)g; }
static inline void HAL_GPIO_WritePin(GPIO_TypeDef *p, uint16_t pin, GPIO_PinState s)
{ (void)p; (void)pin; (void)s; }
static inline GPIO_PinState HAL_GPIO_ReadPin(GPIO_TypeDef *p, uint16_t pin)
{ (void)p; (void)pin; return GPIO_PIN_SET; }
static inline void HAL_GPIO_TogglePin(GPIO_TypeDef *p, uint16_t pin) { (void)p; (void)pin; }

/* ---------------- 系统 ---------------- */
#define FLASH_LATENCY_2 2U
static inline void HAL_Init(void) {}
static inline void HAL_Delay(uint32_t ms) { (void)ms; }
static inline uint32_t HAL_GetTick(void) { return 0; }

/* ---------------- RCC ---------------- */
#define RCC_OSCILLATORTYPE_HSE 0x01U
#define RCC_OSCILLATORTYPE_LSE 0x02U
#define RCC_OSCILLATORTYPE_LSI 0x04U
#define RCC_HSE_ON 0x01U
#define RCC_LSE_ON 0x01U
#define RCC_LSI_ON 0x01U
#define RCC_PLL_ON 0x01U
#define RCC_PLLSOURCE_HSE 0x00010000U
#define RCC_PLL_MUL9 0x000C0000U
#define RCC_SYSCLKSOURCE_PLLCLK 0x02U
#define RCC_CLOCKTYPE_HCLK 0x01U
#define RCC_CLOCKTYPE_SYSCLK 0x02U
#define RCC_CLOCKTYPE_PCLK1 0x04U
#define RCC_CLOCKTYPE_PCLK2 0x08U
#define RCC_SYSCLK_DIV1 0x00U
#define RCC_HCLK_DIV1 0x00U
#define RCC_HCLK_DIV2 0x00000008U
#define RCC_RTCCLKSOURCE_LSE 0x00000100U
#define RCC_RTCCLKSOURCE_LSI 0x00000200U

typedef struct {
    uint32_t OscillatorType;
    uint32_t HSEState;
    uint32_t LSEState;
    uint32_t LSIState;
    struct { uint32_t PLLState; uint32_t PLLSource; uint32_t PLLMUL; } PLL;
} RCC_OscInitTypeDef;

typedef struct {
    uint32_t ClockType;
    uint32_t SYSCLKSource;
    uint32_t AHBCLKDivider;
    uint32_t APB1CLKDivider;
    uint32_t APB2CLKDivider;
} RCC_ClkInitTypeDef;

static inline HAL_StatusTypeDef HAL_RCC_OscConfig(RCC_OscInitTypeDef *o)
{ (void)o; return HAL_OK; }
static inline void HAL_PWR_EnableBkUpAccess(void) {}
static inline HAL_StatusTypeDef HAL_RCC_ClockConfig(RCC_ClkInitTypeDef *c, uint32_t lat)
{ (void)c; (void)lat; return HAL_OK; }
#define __HAL_RCC_PWR_CLK_ENABLE()   do {} while (0)
#define __HAL_RCC_BKP_CLK_ENABLE()   do {} while (0)
#define __HAL_RCC_RTC_CONFIG(x)      do {} while (0)
#define __HAL_RCC_RTC_ENABLE()       do {} while (0)
#define __HAL_RCC_GPIOA_CLK_ENABLE() do {} while (0)
#define __HAL_RCC_GPIOB_CLK_ENABLE() do {} while (0)
#define __HAL_RCC_GPIOC_CLK_ENABLE() do {} while (0)

/* ---------------- I2C ---------------- */
#define I2C_MEMADD_SIZE_8BIT 0x01U
#define I2C_DUTYCYCLE_2 0U
#define I2C_ADDRESSINGMODE_7BIT 0x00000002U
#define I2C_DUALADDRESS_DISABLE 0U
#define I2C_GENERALCALL_DISABLE 0U
#define I2C_NOSTRETCH_DISABLE 0U

typedef struct {
    uint32_t ClockSpeed;
    uint32_t DutyCycle;
    uint32_t OwnAddress1;
    uint32_t AddressingMode;
    uint32_t DualAddressMode;
    uint32_t OwnAddress2;
    uint32_t GeneralCallMode;
    uint32_t NoStretchMode;
} I2C_InitTypeDef;

typedef struct {
    I2C_TypeDef *Instance;
    I2C_InitTypeDef Init;
} I2C_HandleTypeDef;

static inline HAL_StatusTypeDef HAL_I2C_Init(I2C_HandleTypeDef *h) { (void)h; return HAL_OK; }
static inline HAL_StatusTypeDef HAL_I2C_DeInit(I2C_HandleTypeDef *h) { (void)h; return HAL_OK; }
static inline HAL_StatusTypeDef HAL_I2C_Mem_Write(I2C_HandleTypeDef *h, uint16_t a, uint16_t r,
    uint16_t sz, const uint8_t *d, uint16_t n, uint32_t t)
{ (void)h; (void)a; (void)r; (void)sz; (void)d; (void)n; (void)t; return HAL_OK; }
static inline HAL_StatusTypeDef HAL_I2C_Mem_Read(I2C_HandleTypeDef *h, uint16_t a, uint16_t r,
    uint16_t sz, uint8_t *d, uint16_t n, uint32_t t)
{ (void)h; (void)a; (void)r; (void)sz; (void)d; (void)n; (void)t; return HAL_OK; }

/* ---------------- SPI ---------------- */
#define SPI_MODE_MASTER 0x00000001U
#define SPI_DIRECTION_2LINES 0U
#define SPI_DATASIZE_8BIT 0U
#define SPI_POLARITY_LOW 0U
#define SPI_PHASE_1EDGE 0U
#define SPI_NSS_SOFT 0x00000200U
#define SPI_BAUDRATEPRESCALER_8 0x00000020U
#define SPI_FIRSTBIT_MSB 0U
#define SPI_TIMODE_DISABLE 0U
#define SPI_CRCCALCULATION_DISABLE 0U

typedef struct {
    uint32_t Mode;
    uint32_t Direction;
    uint32_t DataSize;
    uint32_t CLKPolarity;
    uint32_t CLKPhase;
    uint32_t NSS;
    uint32_t BaudRatePrescaler;
    uint32_t FirstBit;
    uint32_t TIMode;
    uint32_t CRCCalculation;
    uint32_t CRCPolynomial;
} SPI_InitTypeDef;

typedef struct {
    SPI_TypeDef *Instance;
    SPI_InitTypeDef Init;
} SPI_HandleTypeDef;

static inline HAL_StatusTypeDef HAL_SPI_Init(SPI_HandleTypeDef *h) { (void)h; return HAL_OK; }
static inline HAL_StatusTypeDef HAL_SPI_Transmit(SPI_HandleTypeDef *h, uint8_t *d, uint16_t n, uint32_t t)
{ (void)h; (void)d; (void)n; (void)t; return HAL_OK; }
static inline HAL_StatusTypeDef HAL_SPI_Receive(SPI_HandleTypeDef *h, uint8_t *d, uint16_t n, uint32_t t)
{ (void)h; (void)d; (void)n; (void)t; return HAL_OK; }

/* ---------------- ADC ---------------- */
#define ADC_SCAN_DISABLE 0U
#define ADC_SOFTWARE_START 0x00000001U
#define ADC_DATAALIGN_RIGHT 0U
#define ADC_CHANNEL_0 0U
#define ADC_SAMPLETIME_239CYCLES_5 0x00000007U

typedef struct {
    uint32_t ScanConvMode;
    uint32_t ContinuousConvMode;
    uint32_t DiscontinuousConvMode;
    uint32_t ExternalTrigConv;
    uint32_t DataAlign;
    uint32_t NbrOfConversion;
} ADC_InitTypeDef;

typedef struct {
    uint32_t Channel;
    uint32_t Rank;
    uint32_t SamplingTime;
} ADC_ChannelConfTypeDef;

typedef struct {
    ADC_TypeDef *Instance;
    ADC_InitTypeDef Init;
} ADC_HandleTypeDef;

static inline HAL_StatusTypeDef HAL_ADC_Init(ADC_HandleTypeDef *h) { (void)h; return HAL_OK; }
static inline HAL_StatusTypeDef HAL_ADC_ConfigChannel(ADC_HandleTypeDef *h, ADC_ChannelConfTypeDef *c)
{ (void)h; (void)c; return HAL_OK; }
static inline HAL_StatusTypeDef HAL_ADC_Start(ADC_HandleTypeDef *h) { (void)h; return HAL_OK; }
static inline HAL_StatusTypeDef HAL_ADC_Stop(ADC_HandleTypeDef *h) { (void)h; return HAL_OK; }
static inline HAL_StatusTypeDef HAL_ADC_PollForConversion(ADC_HandleTypeDef *h, uint32_t t)
{ (void)h; (void)t; return HAL_OK; }
static inline uint32_t HAL_ADC_GetValue(ADC_HandleTypeDef *h) { (void)h; return 2048; }

/* ---------------- UART ---------------- */
#define UART_WORDLENGTH_8B 0U
#define UART_STOPBITS_1 0U
#define UART_PARITY_NONE 0U
#define UART_MODE_TX_RX 0x0000000CU
#define UART_HWCONTROL_NONE 0U

typedef struct {
    uint32_t BaudRate;
    uint32_t WordLength;
    uint32_t StopBits;
    uint32_t Parity;
    uint32_t Mode;
    uint32_t HwFlowCtl;
} UART_InitTypeDef;

typedef struct {
    USART_TypeDef *Instance;
    UART_InitTypeDef Init;
} UART_HandleTypeDef;

static inline HAL_StatusTypeDef HAL_UART_Init(UART_HandleTypeDef *h) { (void)h; return HAL_OK; }
static inline HAL_StatusTypeDef HAL_UART_Transmit(UART_HandleTypeDef *h, uint8_t *d, uint16_t n, uint32_t t)
{ (void)h; (void)d; (void)n; (void)t; return HAL_OK; }
static inline HAL_StatusTypeDef HAL_UART_Receive_IT(UART_HandleTypeDef *h, uint8_t *d, uint16_t n)
{ (void)h; (void)d; (void)n; return HAL_OK; }
void HAL_UART_RxCpltCallback(UART_HandleTypeDef *huart) __attribute__((weak));
void HAL_UART_ErrorCallback(UART_HandleTypeDef *huart) __attribute__((weak));
#define __HAL_UART_CLEAR_PEFLAG(h)  do { (void)(h); } while (0)
#define __HAL_UART_CLEAR_FEFLAG(h)  do { (void)(h); } while (0)
#define __HAL_UART_CLEAR_NEFLAG(h)  do { (void)(h); } while (0)
#define __HAL_UART_CLEAR_OREFLAG(h) do { (void)(h); } while (0)

/* ---------------- RTC ---------------- */
#define RTC_FORMAT_BIN 0U
#define RTC_OUTPUTSOURCE_NONE 0x00000000U

typedef struct {
    uint32_t AsynchPrediv;
    uint32_t OutPut;
} RTC_InitTypeDef;

typedef struct {
    uint8_t Hours;
    uint8_t Minutes;
    uint8_t Seconds;
} RTC_TimeTypeDef;

typedef struct {
    uint8_t WeekDay;
    uint8_t Month;
    uint8_t Date;
    uint8_t Year;
} RTC_DateTypeDef;

typedef struct {
    RTC_TypeDef *Instance;
    RTC_InitTypeDef Init;
} RTC_HandleTypeDef;

static inline HAL_StatusTypeDef HAL_RTC_Init(RTC_HandleTypeDef *h) { (void)h; return HAL_OK; }
static inline HAL_StatusTypeDef HAL_RTC_GetTime(RTC_HandleTypeDef *h, RTC_TimeTypeDef *t, uint32_t f)
{ (void)h; (void)t; (void)f; return HAL_OK; }
static inline HAL_StatusTypeDef HAL_RTC_GetDate(RTC_HandleTypeDef *h, RTC_DateTypeDef *d, uint32_t f)
{ (void)h; (void)d; (void)f; return HAL_OK; }
static inline HAL_StatusTypeDef HAL_RTC_SetTime(RTC_HandleTypeDef *h, RTC_TimeTypeDef *t, uint32_t f)
{ (void)h; (void)t; (void)f; return HAL_OK; }
static inline HAL_StatusTypeDef HAL_RTC_SetDate(RTC_HandleTypeDef *h, RTC_DateTypeDef *d, uint32_t f)
{ (void)h; (void)d; (void)f; return HAL_OK; }

#endif /* STM32F1XX_HAL_STUB_H */
