#ifndef WRAPPER_H_
#define WRAPPER_H_

#include <stdint.h>

/* Lien entre l'application et le materiel.
 * Pour changer de capteur, seul wrapper.c est a modifier. */

#define WRAPPER_MAX_SENSORS		2

/* Capteurs de temperature (numerotes de 0 a WRAPPER_MAX_SENSORS - 1) */
uint8_t	WRAPPER_SensorInit(void);
uint8_t	WRAPPER_Measure(void);
float	WRAPPER_GetTemperature(uint8_t sensor);
void	WRAPPER_SetAlarm(uint8_t sensor, int8_t high, int8_t low);
uint8_t	WRAPPER_GetAlarm(uint8_t sensor, int8_t* high, int8_t* low);
uint8_t	WRAPPER_IsInAlarm(uint8_t sensor);

/* LED, bouton et temporisation */
void	WRAPPER_SetLed(uint8_t led, uint8_t on);
uint8_t	WRAPPER_ButtonPressed(void);
void	WRAPPER_Delay(uint32_t ms);

#endif
