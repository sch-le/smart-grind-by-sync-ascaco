#include <Arduino.h>

#include "HX711.h"              /* wegen Wägezelle */
#include <Preferences.h>        /* wegen Flashzugriff */

#define LOADCELL_DOUT_PIN       10u
#define LOADCELL_SCK_PIN        17u
#define LOADCELL_SCALE_UNIT     1.0f
#define LOADCELL_NUM_AVG        2u   /* Anzahl an Lesevorgängen zur Mittelwertbildung */
#define LOADCELL_NUM_AVG_TARE   25u  /* Anzahl an Lesevorgängen zur Mittelwertbildung */
#define LOADCELL_NUM_AVG_CAL    50u  /* Anzahl an Lesevorgängen zur Mittelwertbildung */

#define LOADCELL_APP_NAME "scale"

static HX711 scale;
Preferences prefs;

/*****************************************************************************/
void InitScale (void)
{
  prefs.begin(LOADCELL_APP_NAME);
  scale.begin(LOADCELL_DOUT_PIN, LOADCELL_SCK_PIN);
  float fCal = prefs.getFloat("fCal", 0.0);   // TODO : Fehlermeldung, wenn nicht Kalibriert
  
  Serial.println("calibrating:");
  Serial.print(" - calibration value:");
  Serial.println(fCal);

  scale.set_scale();
  scale.tare(LOADCELL_NUM_AVG_TARE);
  scale.set_scale(fCal);
}

/*****************************************************************************/
void CalibrateScale (float fWeigth)
{
  Serial.println("calibrating:");
  scale.set_scale();


  /* Wägezelle tarieren */
  Serial.print(" - tareing...");
  scale.tare(LOADCELL_NUM_AVG_TARE);
  Serial.println(" done!");

  Serial.println(" - place weigth!");
  sleep(5u);

  /* Kalibrierwert für bekanntes Gewicht bestimmen */
  Serial.print(" - calibrating");
  float fCal = scale.get_units(LOADCELL_NUM_AVG_CAL);
  fCal = fCal / fWeigth;
  Serial.println(" done!");

  /* Wägezelle kalibrieren */
  Serial.print(" - calibration value:");

  /* Kalibrierwert im Flash speichern*/
  prefs.putFloat("fCal", fCal);
  scale.set_scale(fCal);
  Serial.println(fCal);
}

/*****************************************************************************/
void TareScale (void)
{
  scale.tare(LOADCELL_NUM_AVG_TARE);
}

/*****************************************************************************/
float ReadScale (void)
{
  return scale.get_units(LOADCELL_NUM_AVG);
}