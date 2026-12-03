#include <stdint.h>
#include <stm32f446xx.h>
#include "main.h"
#include "gpio.h"

void GPIO_Init(void){
	/* Clock Init */
	RCC->AHB1ENR |= RCC_AHB1ENR_GPIOAEN | RCC_AHB1ENR_GPIOCEN;

	/* GPIO Init */
	GPIOA->MODER |= OUTPUT_MODE <<10;		// PA5 Output LED
	GPIOC->MODER |= INPUT_MODE	<< 26;		// PC13 Input Push-Button

	GPIOA->MODER |= OUTPUT_MODE << 20;		// PA10 Output One-Wire
	GPIOA->OTYPER |= 1 << 10;				// PA10 Open drain
	GPIOA->PUPDR |= 1 << 20;				// PA10 Pull-up interne

	RCC->AHB1ENR |= RCC_AHB1ENR_GPIOBEN;	// Horloge du port B
	GPIOB->MODER |= OUTPUT_MODE << 10;		// PB5 Output LED capteur 1 (D4)
	GPIOB->MODER |= OUTPUT_MODE << 20;		// PB10 Output LED capteur 2 (D6)

}


void GPIO_SetPin(GPIO_TypeDef* GPIO, uint16_t pin){
	GPIO->ODR |= 1 << pin ;
}

void GPIO_ResetPin(GPIO_TypeDef* GPIO, uint16_t pin){
	GPIO->ODR &= ~(1 << pin) ;
}

void GPIO_TogglePin(GPIO_TypeDef* GPIO, uint16_t pin){
	GPIO->ODR ^= 1 << pin ;
}

uint16_t GPIO_ReadPin(GPIO_TypeDef* GPIO, uint16_t pin){
	if((GPIO->IDR & (1 << pin)) !=0)	return 1;
	else 								return 0;
}
