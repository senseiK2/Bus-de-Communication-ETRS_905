#include <stdint.h>
#include <stm32f446xx.h>
#include "gpio.h"
#include "timer.h"
#include "ds18b20.h"
#include "wrapper.h"

/* Materiel utilise : capteurs DS18B20 sur PA10, LED sur PB5 et PB10, bouton B1 sur PC13 */

static ONEWIRE_PINOUT oneWire_Pinout = {GPIOA, 10};				// PA10 (D2)
static uint8_t roms[WRAPPER_MAX_SENSORS][ONEWIRE_ROM_SIZE];		// Identifiants des capteurs trouves
static uint8_t sensorCount = 0;

static const uint16_t ledPins[WRAPPER_MAX_SENSORS] = {5, 10};	// PB5 (D4), PB10 (D6)


/* ===== Capteurs de temperature ===== */

/* Cherche les capteurs. Retourne le nombre de capteurs trouves. */
uint8_t WRAPPER_SensorInit(void)
{
	sensorCount = DS18B20_FindSensors(&oneWire_Pinout, roms, WRAPPER_MAX_SENSORS);
	return sensorCount;
}

/* Lance une mesure sur tous les capteurs. Retourne 0 si aucun capteur ne repond. */
uint8_t WRAPPER_Measure(void)
{
	return DS18B20_ConvertAll(&oneWire_Pinout);
}

/* Temperature de la derniere mesure, en degC */
float WRAPPER_GetTemperature(uint8_t sensor)
{
	return DS18B20_ReadTemperature(&oneWire_Pinout, roms[sensor]);
}

/* Enregistre la plage autorisee d'un capteur (degC entiers) */
void WRAPPER_SetAlarm(uint8_t sensor, int8_t high, int8_t low)
{
	DS18B20_SetAlarmRom(&oneWire_Pinout, roms[sensor], high, low);
}

/* Lit la plage autorisee d'un capteur. Retourne 0 si la lecture a echoue. */
uint8_t WRAPPER_GetAlarm(uint8_t sensor, int8_t* high, int8_t* low)
{
	return DS18B20_GetAlarmRom(&oneWire_Pinout, roms[sensor], high, low);
}

/* Retourne 1 si la derniere mesure du capteur est hors de sa plage */
uint8_t WRAPPER_IsInAlarm(uint8_t sensor)
{
	return DS18B20_IsInAlarm(&oneWire_Pinout, roms[sensor]);
}


/* ===== LED, bouton et temporisation ===== */

void WRAPPER_SetLed(uint8_t led, uint8_t on)
{
	if (on)
		GPIO_SetPin(GPIOB, ledPins[led]);
	else
		GPIO_ResetPin(GPIOB, ledPins[led]);
}

/* Retourne 1 si le bouton B1 est appuye */
uint8_t WRAPPER_ButtonPressed(void)
{
	return GPIO_ReadPin(GPIOC, 13) == 0;
}

void WRAPPER_Delay(uint32_t ms)
{
	SYSTICK_Delay(ms);
}
