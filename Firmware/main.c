#include <p30fxxxx.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "timer2.h"
#include "adc.h"

#define FCY 10000000UL
#include <libpic30.h>

_FOSC(CSW_FSCM_OFF & XT_PLL4);
_FWDT(WDT_OFF);

#define PWM_PERIODA 5000
#define GRANICA_FOTO 1200
#define RADNA_BRZINA 1000 
#define GRANICA_PREPREKE 80.0 // Distanca u cm

volatile char buf[10];
volatile int n = 0;
volatile int nova_komanda = 0;

volatile unsigned int f_prednji, f_zadnji, f_lijevo, f_desno;

typedef enum {
 STANJE_STOP,
 STANJE_NAPRED,
 STANJE_NAZAD,
 STANJE_LIJEVO,
 STANJE_DESNO
} stanje_t;

volatile stanje_t stanje = STANJE_STOP;

// --- PREKID ZA ADC (Fotootpornici) ---
void __attribute__((interrupt, no_auto_psv)) _ADCInterrupt(void)
{
 f_prednji = ADCBUF0;
 f_desno = ADCBUF1;
 f_lijevo = ADCBUF2;
 f_zadnji = ADCBUF3;
 IFS0bits.ADIF = 0;
}

// --- PREKID ZA UART1 (BLUETOOTH) ---
void __attribute__((interrupt, no_auto_psv)) _U1RXInterrupt(void) {
 char c = U1RXREG;
 if (c == '\r' || c == '\n' || c == ' ') {
 if (n > 0) {
 buf[n] = '\0';
 nova_komanda = 1; 
 }
 } else {
 if (n < 9) buf[n++] = c;
 }
 IFS0bits.U1RXIF = 0;
}

// --- FUNKCIJE ---

void pwm_init(void) {
 TRISDbits.TRISD0 = 0;
 TRISDbits.TRISD1 = 0;
 OpenTimer2(T2_ON & T2_IDLE_CON & T2_GATE_OFF & T2_PS_1_8 & T2_SOURCE_INT, PWM_PERIODA);
 OC1RS = 0; OC1CONbits.OCTSEL = 0; OC1CONbits.OCM = 0b110;
 OC2RS = 0; OC2CONbits.OCTSEL = 0; OC2CONbits.OCM = 0b110;
}

void initUART1(void) {
 U1BRG = 0x0040; 
 U1MODEbits.ALTIO = 0; 
 U1STA &= 0xfffc;
 IFS0bits.U1RXIF = 0; IEC0bits.U1RXIE = 1; IPC2bits.U1RXIP = 4; 
 U1MODEbits.UARTEN = 1; U1STAbits.UTXEN = 1; 
}

void MotorPins() {
 TRISFbits.TRISF0 = 0; TRISFbits.TRISF1 = 0;
 TRISDbits.TRISD2 = 0; TRISDbits.TRISD8 = 0;
}

void StopMotors() {
 LATFbits.LATF0 = 0; LATFbits.LATF1 = 0;
 LATDbits.LATD2 = 0; LATDbits.LATD8 = 0;
 OC1RS = 0; OC2RS = 0;
}

void DriveForward() {
 LATFbits.LATF0 = 0; LATFbits.LATF1 = 0;
 LATDbits.LATD2 = 1; LATDbits.LATD8 = 0;
 OC1RS = RADNA_BRZINA; OC2RS = RADNA_BRZINA;
}

void DriveBackward() {
 LATFbits.LATF0 = 0; LATFbits.LATF1 = 0;
 LATDbits.LATD2 = 0; LATDbits.LATD8 = 1;
 OC1RS = RADNA_BRZINA; OC2RS = RADNA_BRZINA;
}

void TurnLeft() {
 LATFbits.LATF0 = 0; LATFbits.LATF1 = 1;
 LATDbits.LATD2 = 1; LATDbits.LATD8 = 0;
 OC1RS = 2400; OC2RS = RADNA_BRZINA;
}

void TurnRight() {
 LATFbits.LATF0 = 1; LATFbits.LATF1 = 0;
 LATDbits.LATD2 = 1; LATDbits.LATD8 = 0;
 OC1RS = 2400; OC2RS = RADNA_BRZINA;
}


float mjeri_napred(void) {
 unsigned int t; unsigned int timeout = 30000;
 LATBbits.LATB3 = 1; __delay_us(10); LATBbits.LATB3 = 0;
 while(PORTBbits.RB2 == 0 && timeout > 0) timeout--;
 if(timeout == 0) return 400.0;
 TMR1 = 0; timeout = 30000;
 while(PORTBbits.RB2 == 1 && timeout > 0) timeout--;
 t = TMR1; return (float)(0.01372 * t); 
}

float mjeri_nazad(void) {
 unsigned int t; unsigned int timeout = 30000;
 LATDbits.LATD3 = 1; __delay_us(10); LATDbits.LATD3 = 0;
 while(PORTDbits.RD9 == 0 && timeout > 0) timeout--;
 if(timeout == 0) return 400.0;
 TMR1 = 0; timeout = 30000;
 while(PORTDbits.RD9 == 1 && timeout > 0) timeout--;
 t = TMR1; return (float)(0.01372 * t);
}

int main(int argc, char** argv) {
 float dP, dZ;
 int brojac_prepreke = 0;

 ADCinit();
 ADCON1bits.ADON = 1;
 ADPCFGbits.PCFG2 = 1; ADPCFGbits.PCFG3 = 1; // Senzori su na digitalnim
 
 TRISBbits.TRISB2 = 1; TRISBbits.TRISB3 = 0;
 TRISDbits.TRISD9 = 1; TRISDbits.TRISD3 = 0;

 initUART1();
 MotorPins();
 pwm_init();
 T1CON = 0x8010; // Tajmer 1 ON

 stanje = STANJE_STOP;
 
 while (1) {
 // 1. Obrada Bluetooth komandi (van prekida radi stabilnosti)
 if (nova_komanda) {
 if (strcmp((char*)buf, "START") == 0) stanje = STANJE_NAPRED;
 else if (strcmp((char*)buf, "STOP") == 0) stanje = STANJE_STOP;
 n = 0;
 nova_komanda = 0;
 }

 // 2. Senzori
 dP = mjeri_napred();
 __delay_ms(2);
 dZ = mjeri_nazad();

 // 3. Logika voznje za svjetlom 
 if (stanje != STANJE_STOP) {
 stanje_t sledece_stanje = stanje;

 if (f_zadnji < 1500) stanje = STANJE_NAZAD;
 else if (f_prednji < 1500) stanje = STANJE_NAPRED;
 else if (f_lijevo < GRANICA_FOTO) stanje = STANJE_LIJEVO;
 else if (f_desno < GRANICA_FOTO) stanje = STANJE_DESNO;
 
 else if (stanje == STANJE_NAZAD) {
 stanje = STANJE_NAZAD; 
 }
 else {
 stanje = STANJE_NAPRED; 
 }


 if ((stanje == STANJE_NAPRED || stanje == STANJE_LIJEVO || stanje == STANJE_DESNO) && dP < 20.0) {
 stanje = STANJE_STOP;
 }
 if (stanje == STANJE_NAZAD && dZ < 20.0) {
 stanje = STANJE_STOP;
 }
 }

 //  Izvrsavanje
 switch(stanje) {
 case STANJE_STOP: StopMotors(); break;
 case STANJE_NAPRED: DriveForward(); break;
 case STANJE_NAZAD: DriveBackward(); break;
 case STANJE_LIJEVO: TurnLeft(); break;
 case STANJE_DESNO: TurnRight(); break;
 }
 
 __delay_ms(10); 
 }
 return 0;
}