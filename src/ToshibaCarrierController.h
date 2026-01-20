/*
  ToshibaCarrierController - Toshiba and Carrier HVAC communication library via Serial Port (CN21 / CN22)
  Copyright (c) 2025 - MaxMacSTN
  
  This library is free software; you can redistribute it and/or
  modify it under the terms of the GNU Lesser General Public
  License as published by the Free Software Foundation; either
  version 2.1 of the License, or (at your option) any later version.
  This library is distributed in the hope that it will be useful,
  but WITHOUT ANY WARRANTY; without even the implied warranty of
  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
  Lesser General Public License for more details.
  You should have received a copy of the GNU Lesser General Public
  License along with this library; if not, write to the Free Software
  Foundation, Inc., 51 Franklin St, Fifth Floor, Boston, MA  02110-1301  USA
*/



#pragma once

#include <Arduino.h>
#include <HardwareSerial.h>
#include "ToshibaCarrierUART.h"

// #define DEBUG 

#define NORMAL_SYNC_INTERVAL 1*60000      //update A/C sensors every X milliseconds, default 1 min.
#define ENERGY_SYNC_INTERVAL 5*60000      //update A/C energy usage every X milliseconds, default 5 min.
#define LOCAL_TIME_SYNC_INTERVAL_HR 12        //Sync local time to A/C every 12Hr
#define SCAN_ALL_INTERVAL 5*60000        //Scan all every 5 mins



#define SETTINGS_CHANGED_CALLBACK_SIGNATURE std::function<void()> settingsChangedCallback
#define STATUS_CHANGED_CALLBACK_SIGNATURE std::function<void()> statusChangedCallback
#define ENERGY_CHANGED_CALLBACK_SIGNATURE std::function<void(uint8_t)> energyChangedCallback
#define AP_MODE_REQUEST_CALLBACK_SIGNATURE std::function<void()> apModeRequestCallback
#define RAW_CMD_IN_CALLBACK_SIGNATURE std::function<void(uint8_t, uint8_t)> rawCmdInCallback

class ToshibaCarrierController
{

public:
  ToshibaCarrierController();
  bool connect(HardwareSerial *serial);
  bool getInitialData();   // Synchronize AC State to local state
  bool update(bool updateAll = false); // Update local settings to AC.

  ToshibaCarrierUART *toshibaCarrierUART{nullptr};


  // Getters & Setters
  void togglePower();
  void setPowerSetting(bool setting);
  bool getPowerSettingBool();
  TC_PWR_STATE getPowerSetting();
  void setPowerSetting(TC_PWR_STATE state);

  TC_MODE getModeSetting();
  void setModeSetting(TC_MODE mode);

  int getTargetTemperature();
  void setTargetTemperature(int targetTemperature);

  TC_FAN_SPEED getFanSpeed();
  void setFanSpeed(TC_FAN_SPEED fanSpeed);

  TC_SWING getSwingSetting();
  void setSwingSetting(TC_SWING swing);

  TC_PWR_LEVEL getPowerLevel();
  void setPowerLevel(TC_PWR_LEVEL powerLevel);

  TC_SPECIAL_MODE getSpecialMode();
  void setSpecialMode(TC_SPECIAL_MODE specialMode);

  void setWiFiLED(TC_WIFI_LED ledMode, bool blocking = false);

  //Energy
  uint32_t getTotalDailyConsumption();
  uint32_t getTotalWeeklyConsumption();
  uint32_t getTotalMonthlyConsumption();
  uint32_t getTotalYearlyConsumption();
  uint16_t* getDailyEnergy(){return dailyEnergyUsage;}
  uint32_t* getWeeklyEnergy(){return weeklyEnergyUsage;}
  uint32_t* getMonthltEnergy(){return monthlyEnergyUsage;}
  uint32_t* getYearlyEnergy(){return yearlyEnergyUsage;}


  // status
  HVACStatus getStatus() { return this->currentStatus; };
  HVACSettings getSettings() { return currentSettings; };
  float getRoomTemperature() { return this->currentStatus.roomTemperature; };
  float getOutsideTemperature() { return this->currentStatus.outsideTemperature; };
  int getEstimatedWattage(){return this->estimatedWattage;};
  String getModelName(){return this->currentStatus.modelName;};
  bool isConnected() { return toshibaCarrierUART->isConnected(); };
  bool isOffTimerEnabled(){return this->currentStatus.offTimerEnabled;};
  bool isSelfCleanRunning(){return this->currentStatus.selfCleanRunning;};
  bool isEnergySupport(){return toshibaCarrierUART->isEnergySupport();};
  bool isACLEDControlSupport(){return acLEDControlSupport;};
  uint32_t getEnergy(){ return this->currentStatus.energyUsage;};
  bool readState();
  void setSyncInterval(unsigned long intervalMs);
  void scanCommands();
  bool setupEnergyMeter();


  // Callbacks
  void setSettingsChangedCallback(SETTINGS_CHANGED_CALLBACK_SIGNATURE);
  void setStatusChangedCallback(STATUS_CHANGED_CALLBACK_SIGNATURE);
  void setEnergyChangedCallback(ENERGY_CHANGED_CALLBACK_SIGNATURE);
  void setACRequestAPModeCallback(AP_MODE_REQUEST_CALLBACK_SIGNATURE);
  void setRawCmdInCallback(RAW_CMD_IN_CALLBACK_SIGNATURE);

  void setLogger(Print* logger);

  String getACInfoResponse(){return this->toshibaCarrierUART->getACinfoResponse();}
  

private:

  HardwareSerial *_serial{nullptr};

  HVACStatus currentStatus{0, 0, false,false, 0 ,"Generic Toshiba/Carrier"};
  HVACSettings currentSettings{TC_PWR_STATE::OFF, TC_MODE::COOL, TC_SWING::OFF, 0, TC_FAN_SPEED::FAN_AUTO, TC_PWR_LEVEL::PCT_100, TC_SPECIAL_MODE::STANDARD};   //Mock Data

  uint16_t dailyEnergyUsage[24];
  uint32_t weeklyEnergyUsage[7];
  uint32_t monthlyEnergyUsage[31];
  uint32_t yearlyEnergyUsage[12];


  SETTINGS_CHANGED_CALLBACK_SIGNATURE{nullptr};
  STATUS_CHANGED_CALLBACK_SIGNATURE{nullptr};
  ENERGY_CHANGED_CALLBACK_SIGNATURE{nullptr};
  AP_MODE_REQUEST_CALLBACK_SIGNATURE{nullptr};
  RAW_CMD_IN_CALLBACK_SIGNATURE{nullptr};

  unsigned long lastNormalSync;
  unsigned long lastEnergySync;
  unsigned long lastScanAll;
  unsigned long normalSyncInterval = NORMAL_SYNC_INTERVAL;
  unsigned long enerySyncInterval = ENERGY_SYNC_INTERVAL;
  unsigned long scanAllInterval = SCAN_ALL_INTERVAL;
  // time_t time = NULL;

  unsigned long lastSendOffTime = 0;      //for self clean check
  unsigned int estimatedWattage = 0;      //for calculating power
  unsigned long lastSyncLocalTime = 0;         //last send time to a/c
  unsigned long selfCleanStartTime = 0;

  bool acLEDControlSupport = true;
  bool firstSyncDone = false;
  
  #ifdef DEBUG
  bool debug = true;
  #else
  bool debug = false;
  #endif

  uint8_t currentPacketIdx = 1;

  Print* _logger ;

  bool parseResponse(ACResponse *response);
  void syncState(bool syncAll);
  void syncEnergy();

  void onFirstQuerySuccess();

  void onQueryResponse(uint8_t command, uint8_t value);
  void onStatusUpdate(uint8_t packetIdx, uint8_t command, uint8_t value);
  void onEnergyUpdate(uint8_t command, uint8_t* data, size_t size);
  void printEnergyDaily();
  void printEnergyWeekly();
  void printEnergyMonthly();
  void printEnergyYearly();
  void estimateWattage(unsigned int currentEnergy);

};

// #endif