////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _PS2CONTROLLER_H_
#define _PS2CONTROLLER_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The PS/2 controller (8042). The keyboard and the mouse are both connected to it and share its ports, so only this
        class uses them.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../../Common/Types.h"
#include "../../Source/Core/Startup.h"
#include "../Core/Locks.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////


/*
 * Keyboard I/O ports.
 */
#define K_RDWR 		     0x60		/* keyboard data & cmds (read/write) */
#define K_STATUS 	     0x64		/* keybd status (read-only) */
#define K_CMD	 	     0x64		/* keybd ctlr command (write-only) */

/*
 * Bit definitions for K_STATUS port.
 */
#define K_OBUF_FUL 	     0x01		/* output (from keybd) buffer full */
#define K_IBUF_FUL 	     0x02		/* input (to keybd) buffer full */
#define K_SYSFLAG	     0x04		/* "System Flag" */
#define K_CMD_DATA	     0x08		/* 1 = input buf has cmd, 0 = data */
#define K_KBD_INHIBIT	 0x10		/* 0 if keyboard inhibited */
#define K_AUX_OBUF_FUL	 0x20		/* 1 = obuf holds aux device data */
#define K_TIMEOUT	     0x40		/* timout error flag */
#define K_PARITY_ERROR	 0x80		/* parity error flag */

/*
 * Keyboard controller commands (sent to K_CMD port).
 */
#define KC_CMD_READ	     0x20		/* read controller command byte */
#define KC_CMD_WRITE	 0x60		/* write controller command byte */
#define KC_CMD_DIS_AUX	 0xa7		/* disable auxiliary device */
#define KC_CMD_ENB_AUX	 0xa8		/* enable auxiliary device */
#define KC_CMD_TEST_AUX	 0xa9		/* test auxiliary device interface */
#define KC_CMD_SELFTEST	 0xaa		/* keyboard controller self-test */
#define KC_CMD_TEST	     0xab		/* test keyboard interface */
#define KC_CMD_DUMP	     0xac		/* diagnostic dump */
#define KC_CMD_DISABLE	 0xad		/* disable keyboard */
#define KC_CMD_ENABLE	 0xae		/* enable keyboard */
#define KC_CMD_RDKBD	 0xc4		/* read keyboard ID */
#define KC_CMD_WIN	     0xd0		/* read  output port */
#define KC_CMD_WOUT	     0xd1		/* write output port */
#define KC_CMD_ECHO	     0xee		/* used for diagnostic testing */
#define KC_CMD_PULSE	 0xff		/* pulse bits 3-0 based on low nybble */

/*
 * Keyboard commands (send to K_RDWR).
 */
#define K_CMD_LEDS	     0xed		/* set status LEDs (caps lock, etc.) */
#define K_CMD_TYPEMATIC	 0xf3		/* set key repeat and delay */
#define K_CMD_ENABLE	 0xf4		/* start reporting keys */

/*
 * Bit definitions for controller command byte (sent following
 * KC_CMD_WRITE command).
 *
 * Bit 0x80 unused, always set to 0. Bit 0x20 has two meanings, only
 * very old controllers without an auxiliary device ignore parity.
 */
#define K_CB_ENBLIRQ	 0x01		/* enable data-ready intrpt */
#define K_CB_AUXIRQ	     0x02		/* enable auxiliary device intrpt */
#define K_CB_AUXDISBLE	 0x20		/* disable auxiliary device */
#define K_CB_SETSYSF	 0x04		/* Set System Flag */
#define K_CB_INHBOVR	 0x08		/* Inhibit Override */
#define K_CB_DISBLE	     0x10		/* disable keyboard */
#define K_CB_IGNPARITY	 0x20		/* ignore parity from keyboard */
#define K_CB_SCAN	     0x40		/* standard scan conversion */

/*
 * Bit definitions for "Indicator Status Byte" (sent after a
 * K_CMD_LEDS command).  If the bit is on, the LED is on.  Undefined
 * bit positions must be 0.
 */
#define K_LED_SCRLLK	 0x1		/* scroll lock */
#define K_LED_NUMLK	     0x2		/* num lock */
#define K_LED_CAPSLK	 0x4		/* caps lock */

/*
 * Bit definitions for "Miscellaneous port B" (K_PORTB).
 */
/* read/write */
#define K_ENABLETMR2	 0x01		/* enable output from timer 2 */
#define K_SPKRDATA	     0x02		/* direct input to speaker */
#define K_ENABLEPRTB	 0x04		/* "enable" port B */
#define K_EIOPRTB	     0x08		/* enable NMI on parity error */
/* read-only */
#define K_REFRESHB	     0x10		/* refresh flag from INLTCONT PAL */
#define K_OUT2B		     0x20		/* timer 2 output */
#define K_ICKB		     0x40		/* I/O channel check (parity error) */

/*
 * Bit definitions for the keyboard controller's output port.
 */
#define KO_SYSRESET	     0x01		/* processor reset */
#define KO_GATE20	     0x02		/* A20 address line enable */
#define KO_AUX_DATA_OUT	 0x04		/* output data to auxiliary device */
#define KO_AUX_CLOCK	 0x08		/* auxiliary device clock */
#define KO_OBUF_FUL      0x10		/* keyboard output buffer full */
#define KO_AUX_OBUF_FUL	 0x20		/* aux device output buffer full */
#define KO_CLOCK	     0x40		/* keyboard clock */
#define KO_DATA_OUT      0x80		/* output data to keyboard */

#define KC_CMD_WR_AUX	 0xd4		/* the next byte written to K_RDWR is for the auxiliary device */

/*
 * Keyboard return codes.
 */
#define K_RET_RESET_DONE 0xaa		/* BAT complete */
#define K_RET_ECHO		 0xee		/* echo after echo command */
#define K_RET_ACK		 0xfa		/* ack */
#define K_RET_RESET_FAIL 0xfc		/* BAT error */
#define K_RET_RESEND	 0xfe		/* resend request */

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////


extern KLOCK gInputLock;	//For the controller, the keys and events that were not read yet, the state of the keyboard and the mouse, and the pointer.

class PS2Controller {
public:
	//Interrupts must be disabled for all of these.
	bool Initialize(BootStatusMsg bootStatusMsg);				//Also initializes the keyboard and the mouse.
	bool SendToKeyboard(byte uByte);	//Returns false if it is not accepted.
	bool SendToMouse(byte uByte);
	bool ReadAnswer(byte *pOut);		//The next byte from the mouse. Returns false if it takes too long.
	void HandleInterrupt(void);			//Also does no harm without an interrupt.

	//Waits until the console of the process is in front and has a key, or a mouse event (if bMouse), without using
	//	the CPU. Returns false if CTRL+C (if bBreak) or the end of the process stopped it.
	static bool WaitForInput(bool bMouse, bool bBreak);
	static void WaitForDesktopInput(void); //Until the console in front is a desktop, and there is a key or mouse event.
	static void WakeWaiters(void);		//Something else they wait for has changed, like the console in front.

private:
	bool HasData(void);
	void WriteCommand(byte uCommand);
	void WriteData(byte uData);
	bool WaitToWrite(void);
	bool WaitForData(void);
	void FlushData(void);
	byte ReadSettings(void);
	void WriteSettings(byte uSettings);

	bool bController;					//There is one.
	bool bKeyboard;						//There is one that answers, or that has sent something.
};

extern PS2Controller *PS2;

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
