#include <stdint.h>
#include <stdio.h>
#include <stm32f446xx.h>
#include "gpio.h"
#include "timer.h"
#include "onewire.h"
#include "ds18b20.h"
#include "test_ds18b20.h"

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
	ONEWIRE_SEARCH search;
	uint8_t count = 0;

	while (count == 0) {
		ONEWIRE_SearchInit(&search);
		while (ONEWIRE_SearchNext(&oneWire_Pinout, &search, ONEWIRE_CMD_SEARCH_ROM)) {
			if (count == TEST_MAX_SENSORS) {
				printf("Plus de %d capteurs : lecture du bus incoherente, verifier la pull-up\r\n", TEST_MAX_SENSORS);
				break;
			}
			for (uint8_t i = 0; i < ONEWIRE_ROM_SIZE; i++)
				roms[count][i] = search.rom[i];
			count++;
		}
		if (count == 0) {
			printf("Aucun capteur trouve\r\n");
			SYSTICK_Delay(2000);
		}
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


/* ===== Cahier de recette, test 3 : alarme et conservation des reglages ===== */

/* LED d'alarme de chaque capteur, configurees en sortie dans GPIO_Init() (gpio.c) */
#define LED_SENSOR_1_PORT	GPIOB
#define LED_SENSOR_1_PIN	5		// PB5 (D4)
#define LED_SENSOR_2_PORT	GPIOB
#define LED_SENSOR_2_PIN	10		// PB10 (D6)

/* Bouton utilisateur B1 de la carte : 0 quand il est appuye */
#define BUTTON_PORT			GPIOC
#define BUTTON_PIN			13

/* Ecarts des seuils hauts par rapport a la temperature ambiante, en degC */
#define ALARM_OFFSET_SENSOR_1	2
#define ALARM_OFFSET_SENSOR_2	5
#define ALARM_LOW_OFFSET		10	// Seuil bas = ambiante - 10 degC pour les deux capteurs


/* Allume ou eteint la LED d'alarme d'un capteur (0 ou 1) */
static void setAlarmLed(uint8_t sensor, uint8_t on)
{
	GPIO_TypeDef* port = (sensor == 0) ? LED_SENSOR_1_PORT : LED_SENSOR_2_PORT;
	uint16_t pin = (sensor == 0) ? LED_SENSOR_1_PIN : LED_SENSOR_2_PIN;

	if (on)	GPIO_SetPin(port, pin);
	else	GPIO_ResetPin(port, pin);
}


/* Compare deux identifiants : 1 s'ils sont identiques */
static uint8_t sameRom(const uint8_t* romA, const uint8_t* romB)
{
	for (uint8_t i = 0; i < ONEWIRE_ROM_SIZE; i++)
		if (romA[i] != romB[i])
			return 0;
	return 1;
}


/* Affiche la plage enregistree dans chaque capteur (seuils TL et TH lus dans sa memoire) */
static void printSettings(uint8_t roms[TEST_MAX_SENSORS][ONEWIRE_ROM_SIZE], uint8_t count)
{
	uint8_t data[DS18B20_SCRATCHPAD_SIZE];

	for (uint8_t s = 0; s < count; s++) {
		printf("Capteur %d : ", s + 1);
		if (DS18B20_ReadAllMemoryRom(&oneWire_Pinout, roms[s], data) == 0)
			printf("absent\r\n");
		else
			printf("plage de %d a %d C\r\n", (int8_t)data[3], (int8_t)data[2]);
	}
	printf("\r\n");
}


/**
 * Test 3 du cahier de recette : alarme et conservation des reglages.
 * Au demarrage : recherche des capteurs, puis affichage des plages enregistrees dans leur EEPROM.
 * Appui sur B1 : enregistre une plage differente dans chaque capteur, calculee a partir de la temperature
 * ambiante (seuil haut a +2 C pour le capteur 1, +5 C pour le capteur 2).
 * Environ toutes les secondes : mesure, puis ALARM SEARCH pour savoir quels capteurs sont en alarme.
 * La LED d'un capteur est allumee tant qu'il est en alarme.
 * Attendu : en chauffant les deux capteurs de 3 C, seule la LED du capteur 1 s'allume ;
 * apres une coupure de courant, les plages affichees au demarrage sont les memes.
 */
void TEST_Ds18b20Alarm(void)
{
	uint8_t roms[TEST_MAX_SENSORS][ONEWIRE_ROM_SIZE];
	float temperatures[TEST_MAX_SENSORS];
	uint8_t inAlarm[TEST_MAX_SENSORS];
	ONEWIRE_SEARCH search;
	uint8_t count;

	printf("\r\n=== Test 3 : alarme et conservation des reglages ===\r\n");

	count = findSensors(roms);
	if (count > 2) {
		printf("Seuls les 2 premiers capteurs ont une LED\r\n");
		count = 2;
	}

	printf("Plages enregistrees dans les capteurs :\r\n");
	printSettings(roms, count);
	printf("Appui long sur B1 : nouvelles plages (capteur 1 : ambiante + %d C, capteur 2 : ambiante + %d C)\r\n\r\n",
			ALARM_OFFSET_SENSOR_1, ALARM_OFFSET_SENSOR_2);

	while(1){
		/* Mesure : les capteurs comparent eux-memes la temperature a leurs seuils */
		if (DS18B20_ConvertAll(&oneWire_Pinout) == 0) {
			printf("Aucun capteur ne repond\r\n");
			setAlarmLed(0, 0);
			setAlarmLed(1, 0);
			SYSTICK_Delay(1000);
			continue;
		}
		for (uint8_t s = 0; s < count; s++)
			temperatures[s] = DS18B20_ReadTemperature(&oneWire_Pinout, roms[s]);

		/* Quels capteurs sont en alarme ? Seuls eux repondent a ALARM SEARCH */
		for (uint8_t s = 0; s < count; s++)
			inAlarm[s] = 0;
		ONEWIRE_SearchInit(&search);
		while (ONEWIRE_SearchNext(&oneWire_Pinout, &search, ONEWIRE_CMD_ALARM_SEARCH)) {
			for (uint8_t s = 0; s < count; s++)
				if (sameRom(search.rom, roms[s]))
					inAlarm[s] = 1;
		}

		/* LED et affichage */
		for (uint8_t s = 0; s < count; s++) {
			setAlarmLed(s, inAlarm[s]);
			printf("Capteur %d :", s + 1);
			if (temperatures[s] == DS18B20_ERROR_TEMPERATURE)
				printf(" absent ");
			else
				printTemperature(temperatures[s]);
			printf(" %s   ", inAlarm[s] ? "ALARME" : "      ");
		}
		printf("\r\n");

		/* Bouton B1 : nouvelles plages a partir de la temperature actuelle */
		if (GPIO_ReadPin(BUTTON_PORT, BUTTON_PIN) == 0) {
			int8_t offsets[2] = {ALARM_OFFSET_SENSOR_1, ALARM_OFFSET_SENSOR_2};
			for (uint8_t s = 0; s < count; s++) {
				int8_t ambient = (int8_t)temperatures[s];
				DS18B20_SetAlarmRom(&oneWire_Pinout, roms[s], ambient + offsets[s], ambient - ALARM_LOW_OFFSET);
			}
			printf("\r\nNouvelles plages enregistrees :\r\n");
			printSettings(roms, count);
			while (GPIO_ReadPin(BUTTON_PORT, BUTTON_PIN) == 0);	// Attente du relachement
		}

		SYSTICK_Delay(250);
	}
}
