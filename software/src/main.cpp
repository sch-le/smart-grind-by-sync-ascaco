#include "Arduino.h"

#include "led.h"
#include "scale.h"

#define COFFEE_PIN D4
#define COFFEE_PIN_OUT D3
#define COFFEE_EXTRACTION_OUT D2
#define COFFEE_PIN_DEBOUCE_DELAY 250u
#define COFFEE_EXTRACTION_TIME 20000u
#define COFFEE_EXTRACTION_DELAY 200u

#define TIME_CYCLE 100u
#define CYCLE_HEARTBEAT 25u
#define CYCLE_OPTO 500u
 
/* Wägezelle */


#define CAL_WEIGTH 200.0

typedef enum {
  COFFEE_INIT,
  COFFEE_CALIBRATE,
  COFFEE_IDLE,
  COFFEE_TARE,
  COFFEE_EXTRACTION,
} ENUM_COFFEE_STATE;

/* Timer */
static uint32_t u32TimeOld;
static uint32_t u32HeartbeatCount;
static uint32_t u32OptoCount;
static boolean xCoffeSwitchState;
static boolean xCaltibrateScale;
static uint64_t u64CoffeSwitchDebounceLastTime;
static uint64_t u64CoffeeExtractionTime;

static ENUM_COFFEE_STATE eCoffeState;

static void OnCoffeeSwitchRising (void);

void setup (void)
{
  /* Heartbeat-LED */
  InitLed();

  /* UART */
  Serial.begin(115200);
  
  /* Wägezelle */
  InitScale();

  /* Kaffe-Extraktion */
  pinMode(COFFEE_EXTRACTION_OUT, OUTPUT);

  /*** Kaffe-Taster ***/
  pinMode(COFFEE_PIN, INPUT);
  xCaltibrateScale = digitalRead(COFFEE_PIN);
  pinMode(COFFEE_PIN_OUT, OUTPUT);
  attachInterrupt(digitalPinToInterrupt(COFFEE_PIN), OnCoffeeSwitchRising, RISING);

  u32TimeOld = 0u;
  u32HeartbeatCount = 0u;
  u32OptoCount = 0u;

  /* PWM-Output PIN 16*/
  /*pinMode(PWM_OUT, OUTPUT);*/
  //writeTrace("eCoffeeState = IDLE");
  
  sleep(5u); // TODO: Vorrübergehend
}

void loop (void)
{
  if((millis() - u32TimeOld) > TIME_CYCLE)
  {
    u32TimeOld = millis();
    
    switch (eCoffeState)
    {
      case COFFEE_INIT:
      {
        digitalWrite(COFFEE_PIN_OUT, HIGH);

        eCoffeState = COFFEE_CALIBRATE;
        Serial.println("eCoffeeState = CALIBRATE");
        
        break;
      }
      case COFFEE_CALIBRATE:
      {
        if (digitalRead(COFFEE_PIN) == HIGH)
        {
          CalibrateScale(200.0);
        }

        eCoffeState = COFFEE_IDLE;
        Serial.println("eCoffeeState = IDLE");

        break;
      }
      case COFFEE_IDLE:
      {
        digitalWrite(COFFEE_EXTRACTION_OUT, LOW);

        if (xCoffeSwitchState)
        {
          
          Serial.println("eCoffeeState = TARE");
          xCoffeSwitchState = false;
          eCoffeState = COFFEE_TARE;
        }
        
        break;
      }
      case COFFEE_TARE:
      {
        /* Wägezelle tarieren */
        TareScale();

        /* Durchlaufzeitüberwachung starten */
        u64CoffeeExtractionTime = millis();
        
        /* Kaffebezug beginnen */
        digitalWrite(COFFEE_EXTRACTION_OUT, HIGH);

        /* Zustandsübergang */
        eCoffeState = COFFEE_EXTRACTION;
        Serial.println("eCoffeeState = EXTRACTION");
      
        break;
      }
      case COFFEE_EXTRACTION:
      {
        float fScale = ReadScale();
        Serial.print("  - scale: ");
        Serial.print(fScale);
        Serial.print("  , time: ");
        Serial.print(millis() - u64CoffeeExtractionTime);
        Serial.println(" ms");

        if ((millis() - u64CoffeeExtractionTime) >=  (COFFEE_EXTRACTION_TIME + COFFEE_EXTRACTION_DELAY))
        {
          Serial.println("  - extraction time reached");

          /* Zustandsübergang */
          eCoffeState = COFFEE_IDLE;
          Serial.println("eCoffeeState = TARE");
        }

        if (fScale >= 36.0)
        {
          Serial.println("  - coffee weigth reached");

          /* Zustandsübergang */
          eCoffeState = COFFEE_IDLE;
          Serial.println("eCoffeeState = TARE");
        }

        if (xCoffeSwitchState)
        {
          /* Zustandsübergang */
          eCoffeState = COFFEE_IDLE;
          Serial.println("eCoffeeState = TARE");
        }

        break;
      }
      default:
        break;
    }
    xCoffeSwitchState = false;

  }
}

void OnCoffeeSwitchRising (void)
{ 
  /* Überprüfen, ob genug Zeit seit dem letzten Interrupt vergangen ist */
  if ((millis() - u64CoffeSwitchDebounceLastTime) > COFFEE_PIN_DEBOUCE_DELAY)
  {
    Serial.println("Toggle");
    /* Zeitstempel aktualisieren */
    u64CoffeSwitchDebounceLastTime = millis();
    xCoffeSwitchState = true;
  }
}