#include "Arduino.h"

#include "led.h"
#include "scale.h"
#include "recipe.h"

#define SERIAL_BAUDRATE 115200u

/* hardware pins */
#define COFFEE_PIN            D4  /* ascaso coffee switch input */
#define COFFEE_PIN_OUT        D3  /* ascaso coffee switch output */
#define COFFEE_EXTRACTION_OUT D2  /* ascaso coffee extraction */

/* manuel extraction without grinder sync */
#define MANUAL_EXTRACTION         true    /* enable manual extraction */
#define MANUAL_EXTRACTION_TIME    30000u  /* extraction time [ms] */
#define MANUAL_EXTRACTION_WEIGTH  36000u  /* extraction weigth [ms] */

#define COFFEE_PIN_DEBOUNCE_DELAY         250u  /* debounce delay for coffee switch [ms] */
#define COFFEE_EXTRACTION_DELAY           200u  /* delay between switch press and extraction start [ms] */
#define COFFEE_EXTRACTION_SWITCH_IMPULSE  50u   /* min. impulse duration [ms] */ 

/* os */
#define TIME_CYCLE  20u /* os cycle periode */
#define HEARTBEAT_COUNT 50u /* heartbeat count for 1s */

/* scale calibration weigth */
#define CAL_WEIGHT 200.0

/* extraction state */
typedef enum {
  STATE_INIT,               /* initialize #TODO: eigentlich nicht benötigt? */
  STATE_CALIBRATE,          /* calibrate scale */
  STATE_WAIT_RECEIPE,       /* wait for recipe */
  STATE_WAIT_SWITCH,        /* wait for coffee switch */
  STATE_TARE,               /* tare scale */
  STATE_START_EXTRACTION,   /* start coffe extraction */
  STATE_EXTRACTION,         /* coffee extraction */
  STATE_SEND_FEEDBACK,      /* send feedback to grinder */
  STATE_WAIT_FEEDBACK       /* wait for grinder ack */
} ENUM_STATE;

/* timer */
static uint32_t u32TimeOld;
static uint32_t u32HeartbeatCount;

/* switch debounce */
static uint64_t u64CoffeSwitchDebounceLastTime;
static uint64_t u64CoffeSwitchImpulseTime;
static uint64_t u64ExtractionStartTime;

static ENUM_STATE eCoffeState;
static boolean xCalibrateScale;
static boolean xCoffeSwitchState;
static boolean xCoffeSwitchRising;

/* extraction parameters*/
static STRUCT_RECIPE sExtractionTarget;
static STRUCT_RECIPE sExtractionActual;

ENUM_RECIPE_STATUS eRecipeRes;

static void OnCoffeeSwitchRising (void);
static void OnCoffeeSwitchFalling (void);
static void OnCoffeeSwitchChange (void);

void setup (void)
{
  InitLed();
  InitScale(); 
  Serial.begin(SERIAL_BAUDRATE);
  
  /* Communication */
  InitRecipe();

  /* Kaffe-Extraktion */
  pinMode(COFFEE_EXTRACTION_OUT, OUTPUT);

  /*** Kaffe-Taster ***/
  pinMode(COFFEE_PIN, INPUT);
  xCalibrateScale = digitalRead(COFFEE_PIN);
  pinMode(COFFEE_PIN_OUT, OUTPUT);
  attachInterrupt(digitalPinToInterrupt(COFFEE_PIN), OnCoffeeSwitchChange, CHANGE);

  u32TimeOld = 0u;
  u32HeartbeatCount = 0u;

#if (defined(MANUAL_EXTRACTION) && (MANUAL_EXTRACTION == true)) 
  sExtractionTarget.u32Weight = MANUAL_EXTRACTION_WEIGTH;
  sExtractionTarget.u32Time = MANUAL_EXTRACTION_TIME;
#else
  sExtractionTarget.u32Weight = 0u;
  sExtractionTarget.u32Time = 0u;
#endif

  Serial.printf("Initialization done!\n");
  Serial.printf("eCoffeeState = STATE_INIT\n");
  
  sleep(5u); // #TODO: Vorrübergehend
}

void loop (void)
{
  if((millis() - u32TimeOld) > TIME_CYCLE)
  {
    u32TimeOld = millis();

    switch (eCoffeState)
    {
      case STATE_INIT:
      {
        digitalWrite(COFFEE_PIN_OUT, HIGH);
        
        /*** transision ***/
        eCoffeState = STATE_CALIBRATE;
        Serial.printf("eCoffeeState = STATE_CALIBRATE\n");
        
        break;
      }
      case STATE_CALIBRATE:
      {
        /* calibrate scale if switch is pressed on startup */
        if (digitalRead(COFFEE_PIN) == HIGH)
        {
          CalibrateScale(CAL_WEIGHT);
        }

        /*** transision ***/
        eCoffeState = STATE_WAIT_RECEIPE;
        Serial.printf("eCoffeeState = STATE_WAIT_RECEIPE\n");

        break;
      }
      case STATE_WAIT_RECEIPE:
      {
        bool xTransition = false;

        #if (defined(MANUAL_EXTRACTION) && (MANUAL_EXTRACTION == true)) 
        xTransition = true;
        #else
        /* wait on recipe from grinder */
        if (IsRecipeAvailable())
        {
          bool finished;
          if (ReceiveRecipe(&sExtractionTarget, &finished))
          { xTransition = true; }
          else { Serial.printf("Error receiving recipe"); }
        }
        #endif
        /*** transision ***/
        if (xTransition)
        {
          eCoffeState = STATE_WAIT_SWITCH;
          Serial.printf("Recipe received:\n  - weight: %d mg, time: %d ms\n",
                          sExtractionTarget.u32Weight, sExtractionTarget.u32Time);
          Serial.printf("eCoffeeState = WAIT_SWITCH\n");
        }
        
        break;
      }
      case STATE_WAIT_SWITCH:
      {
        // #TODO: Vorerst zum Testen
        //delay(5000u);
        //eCoffeState = STATE_START_EXTRACTION;
        //Serial.printf("eCoffeeState = STATE_SEND_FEEDBACK\n");
        //sExtractionActual.u32Weight = 36000u;
        //sExtractionActual.u32Time = 30000u;

        /*** transision ***/
        if (xCoffeSwitchState)
        {
          Serial.printf("eCoffeeState = START_EXTRACTION\n");
          xCoffeSwitchState = false;
          eCoffeState = STATE_START_EXTRACTION;
        }
        
        break;
      }
      case STATE_TARE:
      {
        TareScale();

        /*** transision ***/
        eCoffeState = STATE_TARE;
        Serial.printf("eCoffeeState = STATE_TARE\n");
      
        break;
      }
      case STATE_START_EXTRACTION:
      {
        /* start extraction */
        u64ExtractionStartTime = millis();
        digitalWrite(COFFEE_EXTRACTION_OUT, HIGH);

        /*** transision ***/
        eCoffeState = STATE_EXTRACTION;
        Serial.printf("eCoffeeState = STATE_START_EXTRACTION\n");
      
        break;
      }
      case STATE_EXTRACTION:
      {
        bool xTransition = false;
        sExtractionActual.u32Weight = (uint32_t)(ReadScale() * 1000.0);
        sExtractionActual.u32Time = millis() - u64ExtractionStartTime;

        //SendRecipe(&sExtractionActual, false);
        
        Serial.printf("  - weight: %d/%d mg, time: %d/%d ms\n",
                      sExtractionActual.u32Weight, sExtractionTarget.u32Weight, sExtractionActual.u32Time, sExtractionTarget.u32Time);
              
        /* coffee weight reached */
        if (sExtractionActual.u32Weight >= sExtractionTarget.u32Weight)
        {
          Serial.printf("  - coffee weight reached\n");
          xTransition = true;
        }
        
        /* extraction timeout */
        if (sExtractionActual.u32Time >= ((sExtractionTarget.u32Time * 2u) + COFFEE_EXTRACTION_DELAY))
        {
          Serial.printf("  - extraction timeout\n");
          xTransition = true;
        }
                      
        /* coffee extraction cancelled by user */
        if (xCoffeSwitchState)
        {
          Serial.printf("  - coffee extraction cancelled\n");
          xTransition = true;
        }

        /*** transition ***/
        if (xTransition)
        {
          digitalWrite(COFFEE_EXTRACTION_OUT, LOW);
        
          #if (defined(MANUAL_EXTRACTION) && (MANUAL_EXTRACTION == true)) 
          eCoffeState = STATE_WAIT_RECEIPE;
          #else
          eCoffeState = STATE_SEND_FEEDBACK;
          #endif
          Serial.printf("eCoffeeState = STATE_FEEDBACK\n");
        }

        break;
      }
      case STATE_SEND_FEEDBACK:
      {
        Serial.printf("extraction finished\n  - extraction weight: %d mg, extraction time: %d ms\n",
                 sExtractionActual.u32Weight, sExtractionActual.u32Time);
        
        (void)SendRecipe(&sExtractionActual, true);
        
        /*** transition ***/
        eCoffeState = STATE_WAIT_FEEDBACK;
        Serial.printf("eCoffeeState = STATE_WAIT_FEEDBACK\n");
        
        break;
      }
      case STATE_WAIT_FEEDBACK:
      {
        eRecipeRes = CycleRecipe();
        if (eRecipeRes = RECIPE_OK)
        { 
          eCoffeState = STATE_WAIT_RECEIPE;
          Serial.printf("eCoffeeState = STATE_WAIT_RECEIPE\n");
        }
        else if (eRecipeRes = RECIPE_ERROR)
        {
          eCoffeState = STATE_WAIT_RECEIPE;
          Serial.printf("ERROR: Sending recipe feedback failed!\n");
        }

        break;
      }
      default:
      {
        break;
      }
    }
    xCoffeSwitchState = false;

    if (u32HeartbeatCount++ >= HEARTBEAT_COUNT)
    {
      u32HeartbeatCount = 0u;
      digitalWrite(LED_BUILTIN, !digitalRead(LED_BUILTIN));
      Serial.printf("Heartbeat\n");
    }
  }
}

void OnCoffeeSwitchRising (void)
{ 
  if ((millis() - u64CoffeSwitchDebounceLastTime) > COFFEE_PIN_DEBOUNCE_DELAY)
  { u64CoffeSwitchImpulseTime = millis(); }
}

void OnCoffeeSwitchFalling (void)
{
  if (((millis() - u64CoffeSwitchImpulseTime) > COFFEE_EXTRACTION_SWITCH_IMPULSE)
      && (u64CoffeSwitchImpulseTime != 0u))
  {
    u64CoffeSwitchDebounceLastTime = millis();
    u64CoffeSwitchImpulseTime = 0u;
    xCoffeSwitchState = true;
    Serial.println("Toggle");
  }
}

void OnCoffeeSwitchChange (void)
{
  if (digitalRead(COFFEE_PIN)) { OnCoffeeSwitchRising(); }
  else { OnCoffeeSwitchFalling(); }
}