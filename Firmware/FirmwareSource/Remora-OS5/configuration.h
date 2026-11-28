#ifndef CONFIGURATION_H
#define CONFIGURATION_H

#define PRU_BASEFREQ    	120000 //40000   // PRU Base thread ISR update frequency (hz)
#define PRU_SERVOFREQ       1000            // PRU Servo thread ISR update freqency (hz)
#define OVERSAMPLE          3
#define SWBAUDRATE          19200           // Software serial baud rate
#define PRU_COMMSFREQ       (SWBAUDRATE * OVERSAMPLE)

#define STEPBIT     		22            	// bit location in DDS accum
#define STEP_MASK   		  (1L<<STEPBIT)

// Step pulse timing, in BASE THREAD PERIODS (1 period = 8.33us at 120kHz).
// Max step rate per axis = PRU_BASEFREQ / (STEP_LEN_TICKS + STEP_SPACE_TICKS).
//   1 / 1  -> 8.3us high,  8.3us low, 60kHz max
//   2 / 1  -> 16.7us high, 8.3us low, 40kHz max
// These are nominal. Each edge is written from the base thread ISR, so an edge
// can be late by however long the ISR is held off (e.g. the __disable_irq()
// buffer copy in RemoraComms), which shortens or lengthens that pulse. With
// 1 / 1 the shortest pulse measured on a FlexiHAL was 5.5us (median ~8us).
// STEP_TICKS in the LinuxCNC flexi component (flexi.h) must equal LEN + SPACE.
#ifndef STEP_LEN_TICKS
#define STEP_LEN_TICKS      1               // periods STEP is held high
#endif
#ifndef STEP_SPACE_TICKS
#define STEP_SPACE_TICKS    1               // min periods STEP is low before the next pulse or a DIR change
#endif
#ifndef DIR_SETUP_TICKS
#define DIR_SETUP_TICKS     1               // min periods between a DIR change and the next STEP
#endif

#define JSON_BUFF_SIZE	    10000			// Jason dynamic buffer size

#define JOINTS			    5				// Number of joints - set this the same as LinuxCNC HAL compenent. Max 8 joints
#define VARIABLES           1             	// Number of command values - set this the same as the LinuxCNC HAL compenent

#define PRU_DATA		    0x64617461 	    // "data" SPI payload
#define PRU_READ            0x72656164      // "read" SPI payload
#define PRU_WRITE           0x77726974      // "writ" SPI payload
#define PRU_ESTOP           0x65737470      // "estp" SPI payload


// Serial configuration
#define TXD0                P0_2            // MBED pin number
#define RXD0                P0_3
#define PC_BAUD             115200          // UART baudrate


#define LOOP_TIME           0.1
#define SPI_ERR_MAX         5
// PRU reset will occur in SPI_ERR_MAX * LOOP_TIME = 0.5sec

// SPI configuration
#define SPI_BUFF_SIZE 		64            	// Size of SPI recieve buffer - same as HAL component, 64

#define MOSI0               P0_18           // RPi SPI
#define MISO0               P0_17
#define SCK0                P0_15
#define SSEL0               P0_16

//#define MOSI1               P0_9            // SD card
//#define MISO1               P0_8
//#define SCK1                P0_7
//#define SSEL1               P0_6



#endif
