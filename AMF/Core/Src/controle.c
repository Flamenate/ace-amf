#include "controle.h"
#include "main.h"
#include "tim.h"
#include "adc.h"
#include "i2c.h"
#include "gpio.h"

static float pid_p = P_pos;
static float pid_i = I_pos;
static float alpha = IIR_ALPHA;

#define VL53L0X_I2C_ADDR_8BIT        0x52U                          /* 0x29 << 1 */
#define VL53L0X_TIMING_BUDGET_US     20000UL                        /* mínimo de la API */
#define VL53L0X_SIGMA_LIMIT_FP       ((FixPoint1616_t)(32 * 65536))   /* 32 mm   */
#define VL53L0X_SIGNAL_LIMIT_FP      ((FixPoint1616_t)(0.25 * 65536)) /* 0.25 Mcps */

#define VL53L0X_XSHUT_PORT   RESET_VL53_GPIO_Port
#define VL53L0X_XSHUT_PIN    RESET_VL53_Pin

#define VL53L0X_CHECK(call)                                  \
    do {                                                     \
    	status = (call);                                     \
    	if (status != VL53L0X_ERROR_NONE) { return status; } \
    } while (0)

void HAL_ADC_ConvCpltCallback(ADC_HandleTypeDef *hadc) {
	// Convertion lecture ADC a courant en ampere
	// adc_raw[0] contient la conversion de la sortie du ampli pour mesurer la courant
	// adc_raw[1] contient la conversion de la tension d'alimentation du fil
	courant = I_MAX * ((float)adc_raw[0] / ADC_I_MAX);
	tension_fil = VCC * ((float)adc_raw[1] / ADC_V_MAX);

	HAL_ADC_Start_DMA(&hadc1, (uint32_t *)adc_raw, 2);
	__HAL_DMA_DISABLE_IT(hadc1.DMA_Handle, DMA_IT_HT);

	// POUR TESTING VITESSE DU SEMAPHORE
	//HAL_GPIO_TogglePin(LED_GPIO_Port, LED_Pin);
	//BaseType_t xHigherPriorityTaskWoken = pdFALSE;

	//xSemaphoreGiveFromISR(semaphore_courant, &xHigherPriorityTaskWoken);

	//portYIELD_FROM_ISR(xHigherPriorityTaskWoken)

}

/**
 * @brief Initialisation de senseur en mode continous back-to-back avec timing budget de 20 ms.
 * @param  dev  Puntero al dispositivo (la capa de plataforma debe poder acceder al I2C).
 * @retval VL53L0X_ERROR_NONE si todo fue bien.
 *
 * Tras llamar a esta función hay que lanzar VL53L0X_StartMeasurement(dev).
 */
VL53L0X_Error VL53L0X_Init(VL53L0X_Dev_t *dev)
{
    VL53L0X_Error status;
    uint32_t refSpadCount;
    uint8_t  isApertureSpads;
    uint8_t  vhvSettings;
    uint8_t  phaseCal;

    dev->I2cHandle = &hi2c1;
    dev->I2cDevAddr      = VL53L0X_I2C_ADDR_8BIT;
    dev->comms_type      = 1;      /* 1 = I2C */
    dev->comms_speed_khz = 400;

    /* Reset hardware: XSHUT a 0, y luego a 1 y esperar el arranque del sensor */
    HAL_GPIO_WritePin(VL53L0X_XSHUT_PORT, VL53L0X_XSHUT_PIN, GPIO_PIN_RESET);
    HAL_Delay(2);
    HAL_GPIO_WritePin(VL53L0X_XSHUT_PORT, VL53L0X_XSHUT_PIN, GPIO_PIN_SET);
    HAL_Delay(5);

    /* --- Inicialización básica de la API --- */
    VL53L0X_CHECK(VL53L0X_DataInit(dev));
    VL53L0X_CHECK(VL53L0X_StaticInit(dev));

    /* --- Calibraciones (solo en el arranque, no afectan a la tasa en régimen) --- */
    VL53L0X_CHECK(VL53L0X_PerformRefCalibration(dev, &vhvSettings, &phaseCal));
    VL53L0X_CHECK(VL53L0X_PerformRefSpadManagement(dev, &refSpadCount, &isApertureSpads));

    /* --- Modo continuo back-to-back: una medida detrás de otra, sin pausa --- */
    VL53L0X_CHECK(VL53L0X_SetDeviceMode(dev, VL53L0X_DEVICEMODE_CONTINUOUS_RANGING));

    /* --- Perfil alta velocidad: límites relajados + timing budget mínimo --- */
    VL53L0X_CHECK(VL53L0X_SetLimitCheckEnable(dev,
                  VL53L0X_CHECKENABLE_SIGMA_FINAL_RANGE, 1));
    VL53L0X_CHECK(VL53L0X_SetLimitCheckEnable(dev,
                  VL53L0X_CHECKENABLE_SIGNAL_RATE_FINAL_RANGE, 1));
    VL53L0X_CHECK(VL53L0X_SetLimitCheckValue(dev,
                  VL53L0X_CHECKENABLE_SIGNAL_RATE_FINAL_RANGE, VL53L0X_SIGNAL_LIMIT_FP));
    VL53L0X_CHECK(VL53L0X_SetLimitCheckValue(dev,
                  VL53L0X_CHECKENABLE_SIGMA_FINAL_RANGE, VL53L0X_SIGMA_LIMIT_FP));
    VL53L0X_CHECK(VL53L0X_SetMeasurementTimingBudgetMicroSeconds(dev, VL53L0X_TIMING_BUDGET_US));

    /* Periodos VCSEL: se dejan los de defecto (14 / 10 PCLK), los más rápidos.
       Los de "long range" (18 / 14) alargan cada medida. */

    /* --- GPIO1 como "nueva medida disponible" (activo en bajo) ---
       Sirve tanto para EXTI como para polling: con esto VL53L0X_GetMeasurementDataReady()
       solo necesita una lectura I2C. */
    VL53L0X_CHECK(VL53L0X_SetGpioConfig(dev, 0,
                  VL53L0X_DEVICEMODE_CONTINUOUS_RANGING,
                  VL53L0X_GPIOFUNCTIONALITY_NEW_MEASURE_READY,
                  VL53L0X_INTERRUPTPOLARITY_LOW));

    VL53L0X_CHECK(VL53L0X_ClearInterruptMask(dev,
                  VL53L0X_REG_SYSTEM_INTERRUPT_GPIO_NEW_SAMPLE_READY));

    return VL53L0X_ERROR_NONE;
}
/*
vl53_status_t vl53l0x_read(uint16_t *dist_mm)
{
    VL53L0X_RangingMeasurementData_t data;
    uint8_t ready = 0;

    if (VL53L0X_GetMeasurementDataReady(pDev, &ready) != VL53L0X_ERROR_NONE)
        return VL53_ERROR;
    if (!ready)
        return VL53_NOT_READY;

    if (VL53L0X_GetRangingMeasurementData(pDev, &data) != VL53L0X_ERROR_NONE)
        return VL53_ERROR;


    VL53L0X_ClearInterruptMask(pDev, VL53L0X_REG_SYSTEM_INTERRUPT_GPIO_NEW_SAMPLE_READY);

    if (data.RangeStatus != 0)
        return VL53_INVALID;

    *dist_mm = data.RangeMilliMeter;
    return VL53_OK;
}
*/
float pid_position(float erreur) {
	static int16_t prev_erreur = 0;
	static float integrale = 0;

	float proportionale = pid_p * erreur;
	float temp = pid_i * DT_pos * ((float)erreur + (float)prev_erreur) * 0.5f;
	integrale += temp;

	prev_erreur = erreur;

	float integrale_max;

	// Limits du partie integrale
	if (proportionale > P_MAX) {
		integrale_max = 0;
	} else {
		integrale_max = P_MAX - proportionale;
	}

	if (integrale > integrale_max) {
		integrale = integrale_max;
	}

	// La masse est plus haute que la consigne -> Le fils doit refroidir
	if (erreur <= 0) {
		return 0.0f;
	}

	// Puissance = P + I
	float consigne_puisance = proportionale;// + integrale;

	// Saturation de la consigne
	if (consigne_puisance > P_MAX) {
		consigne_puisance = P_MAX;
	}

	return consigne_puisance;
}

uint16_t iir(float x) {
	// yn = yn-1 + alpha * (xn - yn-1)  yn-1 est la dernier sortie du filtre -> position
	float y = position + alpha * (x - position);

	return (uint16_t)y;
}

void set_pwm_duty(float duty) {
	__HAL_TIM_SET_COMPARE(&htim3, TIM_CHANNEL_1, (float)(duty * __HAL_TIM_GET_AUTORELOAD(&htim3)));
}

void pid_set_p(float P) {
	pid_p = P;
}

void pid_set_i(float I) {
	pid_i = I;
}

void iir_set_alpha(float new_alpha) {
	alpha = new_alpha;
}
