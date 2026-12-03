#include <stdint.h>
#include "timer.h"
#include "onewire.h"
#include "ds18b20.h"

/* Une transaction avec le DS18B20 suit toujours le meme format :
 *  (1) Reset
 *  (2) Commande ROM : SKIP_ROM, un seul capteur sur le bus
 *  (3) Commande memoire
 *  (4) Donnees */


/**
 * Verifie la presence d'au moins un capteur sur le bus.
 * @return 1 si un capteur repond au Reset, 0 sinon
 */
uint8_t DS18B20_TestPresence(ONEWIRE_PINOUT* oneWire_Pinout)
{
	return ONEWIRE_Reset(oneWire_Pinout);
}


/**
 * Lance une conversion puis lit la temperature.
 * La temperature est codee sur 16 bits signes (octets 0 et 1 du scratchpad), au pas de 1/16 degC.
 * Fonction bloquante : environ 750 ms (temps de conversion en 12 bits).
 * @return la temperature en degC, ou DS18B20_ERROR_TEMPERATURE si aucun capteur ne repond
 */
float DS18B20_GetTemperature(ONEWIRE_PINOUT* oneWire_Pinout)
{
	uint8_t lsb, msb;
	int16_t raw;

	/* Conversion de la temperature */
	if (ONEWIRE_Reset(oneWire_Pinout) == 0)
		return DS18B20_ERROR_TEMPERATURE;
	ONEWIRE_WriteByte(oneWire_Pinout, DS18B20_CMD_SKIP_ROM);
	ONEWIRE_WriteByte(oneWire_Pinout, DS18B20_CMD_CONVERT_T);
	SYSTICK_Delay(DS18B20_CONVERSION_TIME_MS);

	/* Lecture des deux octets de temperature */
	if (ONEWIRE_Reset(oneWire_Pinout) == 0)
		return DS18B20_ERROR_TEMPERATURE;
	ONEWIRE_WriteByte(oneWire_Pinout, DS18B20_CMD_SKIP_ROM);
	ONEWIRE_WriteByte(oneWire_Pinout, DS18B20_CMD_READ_SCRATCHPAD);
	lsb = ONEWIRE_ReadByte(oneWire_Pinout);
	msb = ONEWIRE_ReadByte(oneWire_Pinout);
	ONEWIRE_Reset(oneWire_Pinout);								// Fin de la lecture, les 7 autres octets sont ignores

	raw = (int16_t)((msb << 8) | lsb);
	return raw / 16.0f;
}


/**
 * Lit les 9 octets du scratchpad :
 *  [0] temperature LSB  [1] temperature MSB  [2] seuil haut TH  [3] seuil bas TL
 *  [4] configuration    [5..7] reserves      [8] CRC
 * @param data tableau d'au moins DS18B20_SCRATCHPAD_SIZE octets
 * @return 1 si la lecture a eu lieu, 0 si aucun capteur ne repond
 */
uint8_t DS18B20_ReadAllMemory(ONEWIRE_PINOUT* oneWire_Pinout, uint8_t* data)
{
	if (ONEWIRE_Reset(oneWire_Pinout) == 0)
		return 0;
	ONEWIRE_WriteByte(oneWire_Pinout, DS18B20_CMD_SKIP_ROM);
	ONEWIRE_WriteByte(oneWire_Pinout, DS18B20_CMD_READ_SCRATCHPAD);
	for (uint8_t i = 0; i < DS18B20_SCRATCHPAD_SIZE; i++)
		data[i] = ONEWIRE_ReadByte(oneWire_Pinout);

	return 1;
}


/**
 * Enregistre les seuils d'alerte haut et bas (en degC entiers).
 * Les seuils sont ecrits dans le scratchpad, puis copies en EEPROM pour etre conserves hors tension.
 * La resolution est remise a 12 bits (l'octet de configuration est ecrit en meme temps).
 * @return 1 si l'ecriture a eu lieu, 0 si aucun capteur ne repond
 */
uint8_t DS18B20_SetAlarm(ONEWIRE_PINOUT* oneWire_Pinout, int8_t high, int8_t low)
{
	/* Ecriture de TH, TL et de la configuration dans le scratchpad */
	if (ONEWIRE_Reset(oneWire_Pinout) == 0)
		return 0;
	ONEWIRE_WriteByte(oneWire_Pinout, DS18B20_CMD_SKIP_ROM);
	ONEWIRE_WriteByte(oneWire_Pinout, DS18B20_CMD_WRITE_SCRATCHPAD);
	ONEWIRE_WriteByte(oneWire_Pinout, (uint8_t)high);
	ONEWIRE_WriteByte(oneWire_Pinout, (uint8_t)low);
	ONEWIRE_WriteByte(oneWire_Pinout, DS18B20_CONFIG_12BITS);

	/* Copie du scratchpad en EEPROM */
	if (ONEWIRE_Reset(oneWire_Pinout) == 0)
		return 0;
	ONEWIRE_WriteByte(oneWire_Pinout, DS18B20_CMD_SKIP_ROM);
	ONEWIRE_WriteByte(oneWire_Pinout, DS18B20_CMD_COPY_SCRATCHPAD);
	SYSTICK_Delay(10);											// Ecriture EEPROM : 10 ms max

	return 1;
}


/* ===== Plusieurs capteurs sur le bus =====
 * Avec SKIP_ROM, tous les capteurs repondent en meme temps : c'est utile pour lancer la conversion,
 * mais pas pour lire, car les reponses se melangent. Pour lire, on designe un seul capteur
 * avec MATCH_ROM suivi de son identifiant. */


/**
 * Lance la conversion de temperature sur tous les capteurs en meme temps, puis attend sa fin.
 * Fonction bloquante : environ 750 ms (temps de conversion en 12 bits), quel que soit le nombre de capteurs.
 * @return 1 si au moins un capteur a repondu, 0 sinon
 */
uint8_t DS18B20_ConvertAll(ONEWIRE_PINOUT* oneWire_Pinout)
{
	if (ONEWIRE_Reset(oneWire_Pinout) == 0)
		return 0;
	ONEWIRE_WriteByte(oneWire_Pinout, DS18B20_CMD_SKIP_ROM);
	ONEWIRE_WriteByte(oneWire_Pinout, DS18B20_CMD_CONVERT_T);
	SYSTICK_Delay(DS18B20_CONVERSION_TIME_MS);

	return 1;
}


/**
 * Lit la derniere temperature convertie par un capteur, designe par son identifiant.
 * A appeler apres DS18B20_ConvertAll().
 * @param rom identifiant du capteur, 8 octets
 * @return la temperature en degC, ou DS18B20_ERROR_TEMPERATURE si aucun capteur ne repond
 */
float DS18B20_ReadTemperature(ONEWIRE_PINOUT* oneWire_Pinout, const uint8_t* rom)
{
	uint8_t lsb, msb;
	int16_t raw;

	if (ONEWIRE_Reset(oneWire_Pinout) == 0)
		return DS18B20_ERROR_TEMPERATURE;
	ONEWIRE_MatchRom(oneWire_Pinout, rom);
	ONEWIRE_WriteByte(oneWire_Pinout, DS18B20_CMD_READ_SCRATCHPAD);
	lsb = ONEWIRE_ReadByte(oneWire_Pinout);
	msb = ONEWIRE_ReadByte(oneWire_Pinout);
	ONEWIRE_Reset(oneWire_Pinout);								// Fin de la lecture, les 7 autres octets sont ignores

	raw = (int16_t)((msb << 8) | lsb);
	return raw / 16.0f;
}


/**
 * Lit les 9 octets du scratchpad d'un capteur, designe par son identifiant.
 * Meme contenu que DS18B20_ReadAllMemory() : [2] seuil haut TH, [3] seuil bas TL, [4] configuration...
 * @param rom identifiant du capteur, 8 octets
 * @param data tableau d'au moins DS18B20_SCRATCHPAD_SIZE octets
 * @return 1 si la lecture a eu lieu, 0 si aucun capteur ne repond
 */
uint8_t DS18B20_ReadAllMemoryRom(ONEWIRE_PINOUT* oneWire_Pinout, const uint8_t* rom, uint8_t* data)
{
	if (ONEWIRE_Reset(oneWire_Pinout) == 0)
		return 0;
	ONEWIRE_MatchRom(oneWire_Pinout, rom);
	ONEWIRE_WriteByte(oneWire_Pinout, DS18B20_CMD_READ_SCRATCHPAD);
	for (uint8_t i = 0; i < DS18B20_SCRATCHPAD_SIZE; i++)
		data[i] = ONEWIRE_ReadByte(oneWire_Pinout);

	return 1;
}


/**
 * Enregistre les seuils d'alerte haut et bas (en degC entiers) d'un seul capteur, designe par son identifiant.
 * Meme sequence que DS18B20_SetAlarm(), avec MATCH_ROM a la place de SKIP_ROM : les autres capteurs
 * gardent leurs propres seuils.
 * @param rom identifiant du capteur, 8 octets
 * @return 1 si l'ecriture a eu lieu, 0 si aucun capteur ne repond
 */
uint8_t DS18B20_SetAlarmRom(ONEWIRE_PINOUT* oneWire_Pinout, const uint8_t* rom, int8_t high, int8_t low)
{
	/* Ecriture de TH, TL et de la configuration dans le scratchpad */
	if (ONEWIRE_Reset(oneWire_Pinout) == 0)
		return 0;
	ONEWIRE_MatchRom(oneWire_Pinout, rom);
	ONEWIRE_WriteByte(oneWire_Pinout, DS18B20_CMD_WRITE_SCRATCHPAD);
	ONEWIRE_WriteByte(oneWire_Pinout, (uint8_t)high);
	ONEWIRE_WriteByte(oneWire_Pinout, (uint8_t)low);
	ONEWIRE_WriteByte(oneWire_Pinout, DS18B20_CONFIG_12BITS);

	/* Copie du scratchpad en EEPROM */
	if (ONEWIRE_Reset(oneWire_Pinout) == 0)
		return 0;
	ONEWIRE_MatchRom(oneWire_Pinout, rom);
	ONEWIRE_WriteByte(oneWire_Pinout, DS18B20_CMD_COPY_SCRATCHPAD);
	SYSTICK_Delay(10);											// Ecriture EEPROM : 10 ms max

	return 1;
}


/**
 * Lit les seuils d'alerte d'un capteur.
 * @return 1 si la lecture a eu lieu, 0 si aucun capteur ne repond
 */
uint8_t DS18B20_GetAlarmRom(ONEWIRE_PINOUT* oneWire_Pinout, const uint8_t* rom, int8_t* high, int8_t* low)
{
	uint8_t data[DS18B20_SCRATCHPAD_SIZE];

	if (DS18B20_ReadAllMemoryRom(oneWire_Pinout, rom, data) == 0)
		return 0;
	*high = (int8_t)data[2];
	*low = (int8_t)data[3];

	return 1;
}


/**
 * Cherche les capteurs du bus (SEARCH ROM) et range leurs identifiants dans roms.
 * @return le nombre de capteurs trouves (au plus max)
 */
uint8_t DS18B20_FindSensors(ONEWIRE_PINOUT* oneWire_Pinout, uint8_t roms[][ONEWIRE_ROM_SIZE], uint8_t max)
{
	ONEWIRE_SEARCH search;
	uint8_t count = 0;

	ONEWIRE_SearchInit(&search);
	while (count < max && ONEWIRE_SearchNext(oneWire_Pinout, &search, ONEWIRE_CMD_SEARCH_ROM)) {
		for (uint8_t i = 0; i < ONEWIRE_ROM_SIZE; i++)
			roms[count][i] = search.rom[i];
		count++;
	}
	return count;
}


/**
 * Indique si un capteur est en alarme (derniere mesure >= seuil haut ou <= seuil bas).
 * Le capteur fait lui-meme la comparaison : seuls les capteurs en alarme repondent a ALARM SEARCH.
 * A appeler apres une conversion.
 * @return 1 si le capteur est en alarme, 0 sinon
 */
uint8_t DS18B20_IsInAlarm(ONEWIRE_PINOUT* oneWire_Pinout, const uint8_t* rom)
{
	ONEWIRE_SEARCH search;
	uint8_t same;

	ONEWIRE_SearchInit(&search);
	while (ONEWIRE_SearchNext(oneWire_Pinout, &search, ONEWIRE_CMD_ALARM_SEARCH)) {
		same = 1;
		for (uint8_t i = 0; i < ONEWIRE_ROM_SIZE; i++)
			if (search.rom[i] != rom[i])
				same = 0;
		if (same)
			return 1;
	}
	return 0;
}
