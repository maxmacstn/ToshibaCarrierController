
#pragma once


#include <Arduino.h>


#define MAX_TARGET_TEMP 30
#define MIN_TARGET_TEMP 17


// Command (Register to set)
enum class TC_Command : uint8_t {
  POWER_STATE = 0x80,
  POWER_SEL = 0x87,
  OFF_TIMER_ENA = 0x94, 
  FAN = 0xA0,
  SWING = 0xA3,
  MODE = 0xB0,
  TARGET_TEMP = 0xB3,
  ROOM_TEMP = 0xBB,
  OUTDOOR_TEMP = 0xBE,
  WIFI_LED = 0xDE, //222        (ON=0x05, OFF=0x00, BLINK=0x01)
  WIFI_LED_2 = 0xDF, //223      (ON=0x00, OFF=0x80)
  SPECIAL_MODE = 0xF7,
  SET_OFF_TIME = 0x96,          //Set time by cmd 0x96, then send cmd 0x94 + payload 0x41 to enable. Cmd 0x94 + payload 0x42 to disable timer.
  SELF_CLEAN = 0xCB,
  ADAPTER_MODE = 0xD0,
  ENERGY_DAILY = 0xD8,          //Get daily energy.     (24 Hrs)
  ENERGY_WEEKLY = 0xD9,         //Get weekly energy.    (7  Days)
  ENERGY_MONTHLY = 0xDA,        //Get monthly energy.   (31 Days)
  ENERGY_YEARLY = 0xDB,         //Get yearly energy.    (12 Months)
  UNKNOWN_1 = 0x88              //Unknown, HVAC send when boot
};


enum class TC_WIFI_LED: uint8_t{
    ON = 0x05,
    BLINK=0x01,      
    OFF = 0x00};
enum class TC_OFF_TIMER_STATE: uint8_t{ ON = 0x41, OFF = 0x42}; 
enum class TC_SELF_CLEAN_STATE: uint8_t{RUNNING = 0x18, OFF = 0x10}; 

// Values (For set)
enum class TC_PWR_STATE : uint8_t { ON = 0x30, OFF = 0x31 };
enum class TC_MODE : uint8_t { AUTO = 0x41, COOL = 0x42, HEAT = 0x43, DRY = 0x44, FAN_ONLY = 0x45 };
enum class TC_SWING : uint8_t {
    OFF = 0x31,
    BOTH = 0x43,
    VERTICAL = 0x41,
    HORIZONTAL = 0x42,
    FIX_1 = 0x50,
    FIX_2 = 0x51,
    FIX_3 = 0x52,
    FIX_4 = 0x53,
    FIX_5 = 0x54,
    H_DA = 0x60, //Gentle touch
     };

enum class TC_FAN_SPEED : uint8_t {
  FAN_QUIET = 0x31,
  FAN_1 = 0x32,
  FAN_2 = 0x33,
  FAN_3 = 0x34,
  FAN_4 = 0x35,
  FAN_5 = 0x36,
  FAN_AUTO = 0x41
};
enum class TC_PWR_LEVEL : uint8_t { PCT_50 = 0x32, PCT_75 = 0x4B, PCT_100 = 0x64 };

enum class TC_SPECIAL_MODE : uint8_t {
    STANDARD = 0x00,
    HI_POWER = 0x01,
    ECO = 0x03,
    FIREPLACE_1 = 0x20,
    FIREPLACE_2 = 0x30,
    EIGHT_DEG = 0x04,
    SILENT_1 = 0x02,
    SILENT_2 = 0x0A,
    SLEEP = 0x05,
    FLOOR = 0x06,
    COMFORT = 0x07
};

enum class TC_ADAPTER_MODE: uint8_t{ AP_MODE = 0x41};


struct HVACSettings
{
  TC_PWR_STATE power;
  TC_MODE mode;
  TC_SWING swing;
  int targetTemperature;
  TC_FAN_SPEED fanSpeed;
  TC_PWR_LEVEL powerLevel;
  TC_SPECIAL_MODE specialMode;
  TC_WIFI_LED wifiLED;
};

struct HVACStatus
{
  float roomTemperature;
  float outsideTemperature;
  bool offTimerEnabled;
  bool selfCleanRunning;
  uint32_t energyUsage; //Wh
  String modelName;
};

static const char* TCPwrStateToStr(TC_PWR_STATE state){
  switch (state){
    case TC_PWR_STATE::OFF:
      return "off";
    case TC_PWR_STATE::ON:
      return "on";
    default:
      return "UNKNOWN";
  }
}

static const char* TCModeToStr(TC_MODE mode) {
    switch (mode) {
        case TC_MODE::AUTO:
            return "auto";
        case TC_MODE::COOL:
            return "cool";
        case TC_MODE::HEAT:
            return "heat";
        case TC_MODE::DRY:
            return "dry";
        case TC_MODE::FAN_ONLY:
            return "fan_only";
        default:
            return "UNKNOWN";
    }
}

static const char* TCSwingToStr(TC_SWING swing) {
    switch (swing) {
        case TC_SWING::OFF:
            return "Off";
        case TC_SWING::BOTH:
            return "Both";
        case TC_SWING::VERTICAL:
            return "Vertical";
        case TC_SWING::HORIZONTAL:
            return "Horizontal";
        case TC_SWING::FIX_1:
            return "Fix 1";
        case TC_SWING::FIX_2:
            return "Fix 2";
        case TC_SWING::FIX_3:
            return "Fix 3";
        case TC_SWING::FIX_4:
            return "Fix 4";
        case TC_SWING::FIX_5:
            return "Fix 5";
        default:
            return "UNKNOWN";
    }
}

static const char* TCFanSpeedToStr(TC_FAN_SPEED speed) {
    switch (speed) {
        case TC_FAN_SPEED::FAN_QUIET:
            return "Quiet";
        case TC_FAN_SPEED::FAN_1:
            return "1";
        case TC_FAN_SPEED::FAN_2:
            return "2";
        case TC_FAN_SPEED::FAN_3:
            return "3";
        case TC_FAN_SPEED::FAN_4:
            return "4";
        case TC_FAN_SPEED::FAN_5:
            return "5";
        case TC_FAN_SPEED::FAN_AUTO:
            return "Auto";
        default:
            return "UNKNOWN";
    }
}

static const char* TCPwrLevelToStr(TC_PWR_LEVEL level) {
    switch (level) {
        case TC_PWR_LEVEL::PCT_50:
            return "50";
        case TC_PWR_LEVEL::PCT_75:
            return "75";
        case TC_PWR_LEVEL::PCT_100:
            return "100";
        default:
            return "UNKNOWN";
    }
}


static const char* TCSpecialModeToStr(TC_SPECIAL_MODE specialMode) {
    switch (specialMode) {
        case TC_SPECIAL_MODE::STANDARD:
            return "Standard";
        case TC_SPECIAL_MODE::HI_POWER:
            return "Hi POWER";
        case TC_SPECIAL_MODE::ECO:
            return "ECO";
        case TC_SPECIAL_MODE::FIREPLACE_1:
            return "Fireplace 1";
        case TC_SPECIAL_MODE::FIREPLACE_2:
            return "Fireplace 2";
        case TC_SPECIAL_MODE::EIGHT_DEG:
            return "8 degrees";
        case TC_SPECIAL_MODE::SILENT_1:
            return "Silent #1";
        case TC_SPECIAL_MODE::SILENT_2:
            return "Silent #2";
        case TC_SPECIAL_MODE::SLEEP:
            return "Sleep";
        case TC_SPECIAL_MODE::FLOOR:
            return "Floor";
        case TC_SPECIAL_MODE::COMFORT:
            return "Comfort";
        default:
            return "UNKNOWN";
    }
}
