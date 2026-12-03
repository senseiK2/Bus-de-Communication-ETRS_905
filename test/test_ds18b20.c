#include <stdint.h>
#include <stdio.h>
#include <stm32f446xx.h>
#include "timer.h"
#include "onewire.h"
#include "ds18b20.h"
#include "test_ds18b20.h"
#include "app.h"

/* Broche du capteur pour les tests, configuree dans GPIO_Init() */
static ONEWIRE_PINOUT oneWire_Pinout = {GPIOA, 10};		// PA10 (D2)


/* Affiche une temperature avec 2 decimales, sans printf flottant */
static void printTemperature(float temperature)
{
	int32_t centi = (int32_t)(temperature * 100.0f);
	char sign = ' ';

	if (centi < 0) {
		sign = '-';
		centi = -centi;
	}
	printf("%c%ld.%02ld C", sign, centi / 100, centi % 100);
}


/**
 * Test de la lecture de temperature.
 * Toutes les secondes environ (conversion de 750 ms + 250 ms) : lecture et affichage de la temperature.
 * Attendu : temperature ambiante (18 a 26 C), qui monte quand on tient le capteur entre les doigts.
 */
void TEST_Ds18b20Temperature(void)
{
	float temperature;

	printf("\r\n=== Test DS18B20 : temperature ===\r\n");

	while(1){
		temperature = DS18B20_GetTemperature(&oneWire_Pinout);

		if (temperature == DS18B20_ERROR_TEMPERATURE) {
			printf("Aucun capteur\r\n");
		} else {
			printf("Temperature :");
			printTemperature(temperature);
			printf("\r\n");
		}
		SYSTICK_Delay(250);
	}
}


/**
 * Test de la lecture de la memoire (scratchpad).
 * Toutes les 2 secondes : lecture des 9 octets et decodage des principaux champs.
 * Attendu : octets 5 a 7 a FF 0C 10 (valeurs fixes du DS18B20), configuration 7F (12 bits).
 */
void TEST_Ds18b20Memory(void)
{
	uint8_t data[DS18B20_SCRATCHPAD_SIZE];

	printf("\r\n=== Test DS18B20 : memoire (scratchpad) ===\r\n");

	while(1){
		SYSTICK_Delay(2000);

		if (DS18B20_ReadAllMemory(&oneWire_Pinout, data) == 0) {
			printf("Aucun capteur\r\n");
			continue;
		}

		printf("Scratchpad :");
		for (uint8_t i = 0; i < DS18B20_SCRATCHPAD_SIZE; i++)
			printf(" %02X", data[i]);
		printf("\r\n  Temperature brute : 0x%02X%02X | TH : %d | TL : %d | Config : 0x%02X\r\n",
				data[1], data[0], (int8_t)data[2], (int8_t)data[3], data[4]);
	}
}


/* ===== Cahier de recette, test 2 : mesure des deux temperatures ===== */

#define TEST_MAX_SENSORS	4		// Au-dela, la lecture du bus est consideree comme incoherente

/* Affiche l'identifiant au format 28-xxxxxxxxxxxx : code famille, puis numero de serie (octets 6 a 1) */
static void printSensorId(const uint8_t* rom)
{
	printf("%02X-", rom[0]);
	for (int8_t i = 6; i >= 1; i--)
		printf("%02X", rom[i]);
}


/**
 * Recherche les capteurs du bus (SEARCH ROM) et range leurs identifiants dans roms.
 * Recommence toutes les 2 s tant qu'aucun capteur n'est trouve, puis affiche les identifiants.
 * @return le nombre de capteurs trouves (au plus TEST_MAX_SENSORS)
 */
static uint8_t findSensors(uint8_t roms[TEST_MAX_SENSORS][ONEWIRE_ROM_SIZE])
{
	uint8_t count = DS18B20_FindSensors(&oneWire_Pinout, roms, TEST_MAX_SENSORS);

	while (count == 0) {
		printf("Aucun capteur trouve\r\n");
		SYSTICK_Delay(2000);
		count = DS18B20_FindSensors(&oneWire_Pinout, roms, TEST_MAX_SENSORS);
	}

	for (uint8_t s = 0; s < count; s++) {
		printf("Capteur %d : ", s + 1);
		printSensorId(roms[s]);
		printf("\r\n");
	}
	printf("\r\n");

	return count;
}


/**
 * Test 2 du cahier de recette : mesure des deux temperatures.
 * Au demarrage : recherche des capteurs (SEARCH ROM) et memorisation de leurs identifiants.
 * Puis environ toutes les secondes : conversion sur tous les capteurs a la fois (SKIP_ROM),
 * lecture de chaque capteur par son identifiant (MATCH_ROM), affichage des temperatures et de l'ecart.
 * Attendu : deux temperatures proches a l'air ambiant ; seule celle du capteur tenu entre les doigts augmente.
 */
void TEST_Ds18b20TwoSensors(void)
{
	uint8_t roms[TEST_MAX_SENSORS][ONEWIRE_ROM_SIZE];
	float temperatures[TEST_MAX_SENSORS];
	uint8_t count;

	printf("\r\n=== Test 2 : mesure des deux temperatures ===\r\n");

	count = findSensors(roms);

	/* Mesures */
	while(1){
		if (DS18B20_ConvertAll(&oneWire_Pinout) == 0) {
			printf("Aucun capteur ne repond\r\n");
			SYSTICK_Delay(1000);
			continue;
		}

		for (uint8_t s = 0; s < count; s++) {
			temperatures[s] = DS18B20_ReadTemperature(&oneWire_Pinout, roms[s]);
			printf("Capteur %d :", s + 1);
			if (temperatures[s] == DS18B20_ERROR_TEMPERATURE)
				printf(" absent");
			else
				printTemperature(temperatures[s]);
			printf("   ");
		}

		if (count == 2 && temperatures[0] != DS18B20_ERROR_TEMPERATURE && temperatures[1] != DS18B20_ERROR_TEMPERATURE) {
			float difference = temperatures[0] - temperatures[1];
			if (difference < 0) difference = -difference;
			printf("| Ecart :");
			printTemperature(difference);
		}
		printf("\r\n");

		SYSTICK_Delay(250);
	}
}


/* Test 3 du cahier de recette : alarme et conservation des reglages.
 * Le test 3 est l'application elle-meme (app/app.c). */
void TEST_Ds18b20Alarm(void)
{
	APP_Init();
	while(1){
		APP_Run();
	}
}
