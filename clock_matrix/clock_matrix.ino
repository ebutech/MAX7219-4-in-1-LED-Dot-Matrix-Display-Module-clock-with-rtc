/*
 * Important notes------------------------------------------------
 * Download and Install these library from library manager
 * Please download the library version as mentioned or else the code may not compile.
 *
 * Used library MD_Parola-main at version 3.5.6
 * Used library MD_MAX72XX-main at version 3.3.0
 * Used library DS3231 at version 1.0.7
 *
 * ---- Localized for Nigeria (WAT, UTC+1, no DST) ----------------
 * Nigeria does not observe daylight saving, so no seasonal offset is
 * needed - the RTC just needs to be set once to correct local time.
 *
 * Time is displayed in 12-hour format (1-12, no AM/PM shown, since the
 * numeric7Seg font doesn't have letter glyphs defined for A/P/M).
 *
 * ---- Setting the date/time manually -----------------------------
 * Set SET_YEAR, SET_MONTH, SET_DATE, SET_HOUR, SET_MINUTE, and
 * SET_SECOND below to whatever you want the clock to read.
 *
 * TO ACTUALLY WRITE THESE VALUES INTO THE RTC CHIP, YOU MUST:
 *
 *   1. Edit the SET_* values below.
 *   2. Change SET_RTC_ON_UPLOAD from 0 to 1.
 *   3. Upload the sketch. (This is the step that writes the values in.)
 *   4. Change SET_RTC_ON_UPLOAD back to 0.
 *   5. Upload again.
 *
 * If you skip step 2 (leave SET_RTC_ON_UPLOAD at 0), editing the SET_*
 * values does NOTHING - the chip just keeps showing whatever was
 * stored before, which is why it can appear "stuck".
 *
 * If you skip step 4/5, the clock will keep resetting to these fixed
 * values every time the board restarts/loses power.
 *
 * IMPORTANT - IF THE DISPLAY SHOWS "1 Jan 2000":
 *
 * This is the DS3231's power-on-reset default. It means the chip has
 * never been successfully programmed, OR it keeps losing its stored
 * time on every power cycle. The most common cause is a missing or dead
 * CR2032 backup battery on the RTC module - check that the board
 * actually has a battery seated correctly in its holder.
 *
 * Without a good battery, the chip forgets everything the instant it
 * loses main power, even if you just wrote the correct time.
 *
 * ---- Display orientation ----------------------------------------
 * The MAX7219 display was physically mounted upside down.
 *
 * To correct this, the program uses:
 *
 *   PA_FLIP_UD = Flip Up/Down
 *   PA_FLIP_LR = Flip Left/Right
 *
 * Applying both flips rotates the display by 180 degrees.
 */

#include <MD_Parola.h>
#include <MD_MAX72xx.h>
#include <SPI.h>
#include "Font_Data.h"
#include <DS3231.h>
#include <Wire.h>

DS3231 Clock;


// ---------------------------------------------------------------
// Nigeria (WAT) timezone settings
// ---------------------------------------------------------------

#define TIMEZONE_OFFSET_HOURS 1

// Set to 1 for ONE upload to write the
// SET_YEAR..SET_SECOND values below into the RTC,
// then set back to 0 and re-upload.
#define SET_RTC_ON_UPLOAD 0


// ---------------------------------------------------------------
// Manual date/time to write to the RTC
// ---------------------------------------------------------------

#define SET_YEAR    26
#define SET_MONTH   8
#define SET_DATE    8
#define SET_HOUR    19
#define SET_MINUTE  38
#define SET_SECOND  0


// ---------------------------------------------------------------
// RTC variables
// ---------------------------------------------------------------

bool Century = false;
bool h12;
bool PM;

byte dd;
byte mm;
byte yyy;

uint16_t h;
uint16_t m;
uint16_t s;


// ---------------------------------------------------------------
// MAX7219 / MD_Parola settings
// ---------------------------------------------------------------

#define MAX_DEVICES 4

#define HARDWARE_TYPE MD_MAX72XX::FC16_HW

// Arduino Nano hardware SPI pins
// CLK  = D13
// DATA = D11
// CS   = D10

#define CLK_PIN   13
#define DATA_PIN  11
#define CS_PIN    10

MD_Parola P = MD_Parola(HARDWARE_TYPE, CS_PIN, MAX_DEVICES);


// ---------------------------------------------------------------
// Display settings
// ---------------------------------------------------------------

#define SPEED_TIME 55
#define PAUSE_TIME 0

#define MAX_MESG 20

char szTime[9];

char szMesg[MAX_MESG + 1] = "";


// ---------------------------------------------------------------
// Custom symbols
// ---------------------------------------------------------------

uint8_t degC[] = {
  6,
  3,
  3,
  56,
  68,
  68,
  68
};

uint8_t degF[] = {
  6,
  3,
  3,
  124,
  20,
  20,
  4
};


// ---------------------------------------------------------------
// Month to string
// ---------------------------------------------------------------

char *mon2str(uint8_t mon, char *psz, uint8_t len)
{
  static const __FlashStringHelper* str[] =
  {
    F("Jan"),
    F("Feb"),
    F("Mar"),
    F("Apr"),
    F("May"),
    F("Jun"),
    F("Jul"),
    F("Aug"),
    F("Sep"),
    F("Oct"),
    F("Nov"),
    F("Dec")
  };

  strncpy_P(
    psz,
    (const char PROGMEM *)str[mon - 1],
    len
  );

  psz[len] = '\0';

  return psz;
}


// ---------------------------------------------------------------
// Day of week to string
// 0 = Sunday
// 1 = Monday
// 2 = Tuesday
// 3 = Wednesday
// 4 = Thursday
// 5 = Friday
// 6 = Saturday
// ---------------------------------------------------------------

char *dow2str(uint8_t dow, char *psz, uint8_t len)
{
  static const __FlashStringHelper* str[] =
  {
    F("Sunday"),
    F("Monday"),
    F("Tuesday"),
    F("Wednesday"),
    F("Thursday"),
    F("Friday"),
    F("Saturday")
  };

  strncpy_P(
    psz,
    (const char PROGMEM *)str[dow],
    len
  );

  psz[len] = '\0';

  return psz;
}


// ---------------------------------------------------------------
// Calculate day of week directly from date
// ---------------------------------------------------------------

uint8_t dayOfWeekFromDate(
  int year,
  int month,
  int day
)
{
  static const int t[] = {
    0, 3, 2, 5, 0, 3,
    5, 1, 4, 6, 2, 4
  };

  if (month < 3)
  {
    year -= 1;
  }

  return (
    year
    + year / 4
    - year / 100
    + year / 400
    + t[month - 1]
    + day
  ) % 7;
}


// ---------------------------------------------------------------
// Get time
// 12-hour format
// ---------------------------------------------------------------

void getTime(char *psz, bool f = true)
{
  s = Clock.getSecond();

  m = Clock.getMinute();

  h = Clock.getHour(
    h12,
    PM
  );

  sprintf(
    psz,
    "%02d%c%02d",
    h,
    (f ? ':' : ' '),
    m
  );
}


// ---------------------------------------------------------------
// Get date
// ---------------------------------------------------------------

void getDate(char *psz)
{
  char szBuf[10];

  dd = Clock.getDate();

  mm = Clock.getMonth(Century);

  yyy = Clock.getYear();

  sprintf(
    psz,
    "%d %s %04d",
    dd,
    mon2str(
      mm,
      szBuf,
      sizeof(szBuf) - 1
    ),
    (yyy + 2000)
  );
}


// ---------------------------------------------------------------
// Manually set RTC
// ---------------------------------------------------------------

#if SET_RTC_ON_UPLOAD

void setRTCManual()
{
  Clock.setYear(SET_YEAR);

  Clock.setMonth(SET_MONTH);

  Clock.setDate(SET_DATE);

  Clock.setHour(SET_HOUR);

  Clock.setMinute(SET_MINUTE);

  Clock.setSecond(SET_SECOND);


  // Calculate day of week

  uint8_t dow0to6 =
    dayOfWeekFromDate(
      2000 + SET_YEAR,
      SET_MONTH,
      SET_DATE
    );

  // DS3231 library expects 1-7

  Clock.setDoW(
    dow0to6 + 1
  );
}

#endif


// ---------------------------------------------------------------
// SETUP
// ---------------------------------------------------------------

void setup(void)
{
  // Start Parola with 2 zones

  P.begin(2);


  // Normal display polarity

  P.setInvert(false);


  // Start I2C

  Wire.begin();


  // Set RTC to 12-hour mode

  Clock.setClockMode(true);


  // -------------------------------------------------------------
  // Write manual RTC time if enabled
  // -------------------------------------------------------------

#if SET_RTC_ON_UPLOAD

  setRTCManual();

#endif


  // -------------------------------------------------------------
  // DISPLAY ORIENTATION FIX
  //
  // The display is physically upside down.
  //
  // PA_FLIP_UD = flip up/down
  // PA_FLIP_LR = flip left/right
  //
  // Both together = 180-degree rotation.
  // -------------------------------------------------------------

  P.setZoneEffect(
    0,
    true,
    PA_FLIP_UD
  );

  P.setZoneEffect(
    0,
    true,
    PA_FLIP_LR
  );


  P.setZoneEffect(
    1,
    true,
    PA_FLIP_UD
  );

  P.setZoneEffect(
    1,
    true,
    PA_FLIP_LR
  );


  // -------------------------------------------------------------
  // Zone 0
  // -------------------------------------------------------------

  P.setZone(
    0,
    MAX_DEVICES - 4,
    MAX_DEVICES - 1
  );


  // -------------------------------------------------------------
  // Zone 1
  // -------------------------------------------------------------

  P.setZone(
    1,
    MAX_DEVICES - 4,
    MAX_DEVICES - 1
  );


  // -------------------------------------------------------------
  // Time display
  // -------------------------------------------------------------

  P.displayZoneText(
    1,
    szTime,
    PA_CENTER,
    SPEED_TIME,
    PAUSE_TIME,
    PA_PRINT,
    PA_NO_EFFECT
  );


  // -------------------------------------------------------------
  // Main display
  // -------------------------------------------------------------

  P.displayZoneText(
    0,
    szMesg,
    PA_CENTER,
    SPEED_TIME,
    0,
    PA_PRINT,
    PA_NO_EFFECT
  );


  // -------------------------------------------------------------
  // Custom temperature characters
  // -------------------------------------------------------------

  P.addChar(
    '$',
    degC
  );

  P.addChar(
    '&',
    degF
  );
}


// ---------------------------------------------------------------
// LOOP
// ---------------------------------------------------------------

void loop(void)
{
  static uint32_t lastTime = 0;

  static uint8_t display = 0;

  static bool flasher = false;


  // -------------------------------------------------------------
  // Animate display
  // -------------------------------------------------------------

  P.displayAnimate();


  // -------------------------------------------------------------
  // Zone 0 ready for next display
  // -------------------------------------------------------------

  if (P.getZoneStatus(0))
  {
    switch (display)
    {
      // ---------------------------------------------------------
      // CASE 0
      // Temperature Celsius
      // ---------------------------------------------------------

      case 0:

        P.setPause(
          0,
          1000
        );

        P.setTextEffect(
          0,
          PA_SCROLL_UP,
          PA_SCROLL_LEFT
        );

        display++;


        dtostrf(
          Clock.getTemperature(),
          3,
          1,
          szMesg
        );


        strcat(
          szMesg,
          "$"
        );


        break;


      // ---------------------------------------------------------
      // CASE 1
      // Temperature Fahrenheit
      // ---------------------------------------------------------

      case 1:

        P.setTextEffect(
          0,
          PA_SCROLL_DOWN,
          PA_SCROLL_LEFT
        );

        display++;


        dtostrf(
          (1.8 * Clock.getTemperature()) + 32,
          3,
          1,
          szMesg
        );


        strcat(
          szMesg,
          "&"
        );


        break;


      // ---------------------------------------------------------
      // CASE 2
      // Time
      // ---------------------------------------------------------

      case 2:

        P.setFont(
          0,
          numeric7Seg
        );


        P.setTextEffect(
          0,
          PA_PRINT,
          PA_NO_EFFECT
        );


        P.setPause(
          0,
          0
        );


        // Update time every second

        if (millis() - lastTime >= 1000)
        {
          lastTime = millis();

          getTime(
            szMesg,
            flasher
          );

          flasher = !flasher;
        }


        // Move to next display after
        // the first 30 seconds

        if (s == 00 && s <= 30)
        {
          display++;

          P.setTextEffect(
            0,
            PA_CLOSING,
            PA_GROW_DOWN
          );
        }


        break;


      // ---------------------------------------------------------
      // CASE 3
      // Day of week
      // ---------------------------------------------------------

      case 3:

        P.setFont(
          0,
          nullptr
        );


        P.setTextEffect(
          0,
          PA_SCROLL_LEFT,
          PA_SCROLL_LEFT
        );


        display++;


        {
          // Get current date

          byte curDate =
            Clock.getDate();

          byte curMonth =
            Clock.getMonth(Century);

          byte curYear =
            Clock.getYear();


          // Calculate day of week

          uint8_t dow0to6 =
            dayOfWeekFromDate(
              2000 + curYear,
              curMonth,
              curDate
            );


          // Convert to text

          dow2str(
            dow0to6,
            szMesg,
            MAX_MESG
          );
        }


        break;


      // ---------------------------------------------------------
      // CASE 4
      // Calendar / Date
      // ---------------------------------------------------------

      case 4:

        P.setTextEffect(
          0,
          PA_SCROLL_LEFT,
          PA_SCROLL_LEFT
        );


        display++;


        getDate(
          szMesg
        );


        break;


      // ---------------------------------------------------------
      // CASE 5
      // Message
      // ---------------------------------------------------------

      case 5:

        P.setTextEffect(
          0,
          PA_SCROLL_LEFT,
          PA_SCROLL_LEFT
        );


        strcpy(
          szMesg,
          "Wicrypt  R and D"
        );


        display = 0;


        break;


      // ---------------------------------------------------------
      // DEFAULT
      // ---------------------------------------------------------

      default:

        display = 0;

        break;
    }


    // Reset zone 0

    P.displayReset(0);
  }
}


//What you should do

//Step 1 — Set your desired time   for  example  
//#define SET_YEAR    26
//#define SET_MONTH   8
//#define SET_DATE    8
//#define SET_HOUR    19
//#define SET_MINUTE  30
//#define SET_SECOND  0
//....Step 2 — Upload once with   #define SET_RTC_ON_UPLOAD 1

//  then  This writes the time into the DS3231.


//Step 3 — Immediately change it to  #define SET_RTC_ON_UPLOAD 0
  // then  Then upload again.




