#include <stdint.h>
#include <stdio.h>
#include "wrapper.h"
#include "app.h"

/* Surveillance de temperature : chaque capteur a sa plage autorisee et sa LED d'alarme.
 * Appui sur le bouton : nouvelles plages a partir de la temperature actuelle. */

static const int8_t highOffsets[WRAPPER_MAX_SENSORS] = {2, 5};	// Seuil haut = ambiante + ecart
#define LOW_OFFSET		10											// Seuil bas = ambiante - 10 C

static uint8_t sensorCount = 0;


/* Affiche une temperature avec 2 decimales, sans printf flottant */
static void printTemperature(float temperature)
{
	int32_t centi = (int32_t)(temperature * 100.0f);

	if (centi < 0) {
		printf("-");
		centi = -centi;
	}
	printf("%ld.%02ld C", centi / 100, centi % 100);
}

/* Affiche la plage de chaque capteur */
static void printSettings(void)
{
	int8_t high, low;

	for (uint8_t s = 0; s < sensorCount; s++) {
		if (WRAPPER_GetAlarm(s, &high, &low))
			printf("Capteur %d : plage de %d a %d C\r\n", s + 1, low, high);
		else
			printf("Capteur %d : absent\r\n", s + 1);
	}
	printf("\r\n");
}


void APP_Init(void)
{
	printf("\r\n=== Surveillance de temperature ===\r\n");

	sensorCount = WRAPPER_SensorInit();
	while (sensorCount == 0) {
		printf("Aucun capteur trouve\r\n");
		WRAPPER_Delay(2000);
		sensorCount = WRAPPER_SensorInit();
	}

	printf("%d capteur(s) trouve(s)\r\n", sensorCount);
	printSettings();
	printf("Appui long sur le bouton : nouvelles plages\r\n\r\n");
}


/* Une mesure : temperatures, alarmes, LED, bouton. A appeler en boucle. */
void APP_Run(void)
{
	float temperatures[WRAPPER_MAX_SENSORS];
	uint8_t inAlarm;

	if (WRAPPER_Measure() == 0) {
		printf("Aucun capteur ne repond\r\n");
		for (uint8_t s = 0; s < WRAPPER_MAX_SENSORS; s++)
			WRAPPER_SetLed(s, 0);
		WRAPPER_Delay(1000);
		return;
	}

	for (uint8_t s = 0; s < sensorCount; s++) {
		temperatures[s] = WRAPPER_GetTemperature(s);
		inAlarm = WRAPPER_IsInAlarm(s);
		WRAPPER_SetLed(s, inAlarm);

		printf("Capteur %d : ", s + 1);
		printTemperature(temperatures[s]);
		printf(inAlarm ? " ALARME   " : "          ");
	}
	printf("\r\n");

	/* Bouton : plages calculees a partir de la temperature actuelle */
	if (WRAPPER_ButtonPressed()) {
		for (uint8_t s = 0; s < sensorCount; s++) {
			int8_t ambient = (int8_t)temperatures[s];
			WRAPPER_SetAlarm(s, ambient + highOffsets[s], ambient - LOW_OFFSET);
		}
		printf("\r\nNouvelles plages :\r\n");
		printSettings();
		while (WRAPPER_ButtonPressed());
	}

	WRAPPER_Delay(250);
}
