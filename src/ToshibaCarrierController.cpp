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

#include "ToshibaCarrierController.h"

#define TAG "TCController"

//-------------- ToshibaCarrierController Class ----------------------

ToshibaCarrierController::ToshibaCarrierController()
{
  toshibaCarrierUART = new ToshibaCarrierUART();
  _logger = &_nullLogger; // Set Mock logger

  toshibaCarrierUART->registerReceivedQueryCallback([this](uint8_t command, uint8_t data)
                                                    { this->onQueryResponse(command, data); });

  toshibaCarrierUART->registerStateUpdateCallback([this](uint8_t packetIdx, uint8_t command, uint8_t data)
                                                  { this->onStatusUpdate(packetIdx, command, data); });

  toshibaCarrierUART->registerEnergyUpdateCallback([this](uint8_t command, uint8_t* data, size_t size)
                                                   { this->onEnergyUpdate(command, data, size); });
}

  //A/C Connection should be start ASAP, otherwise A/C might not be able to connect or unexpectedly on after getting powered.
bool ToshibaCarrierController::connect(HardwareSerial *serial)
{
  this->_serial = serial;
  toshibaCarrierUART->setSerial(serial);
  bool res = toshibaCarrierUART->setup();   // Warning: after initial connection, HVAC may send unknown message. Using blocking read afterwards may cause problem.
  if (res)
  {
    getInitialData();
  }

  _logger->println("AC connecting done: " + String((res)? "SUCCESS":"FAILED"));
  return res;

}

bool ToshibaCarrierController::getInitialData()
{

  _logger->println("Getting all initial data.");

  TC_Command initialQueries[] = {TC_Command::POWER_STATE, TC_Command::MODE, TC_Command::TARGET_TEMP, TC_Command::FAN, TC_Command::POWER_SEL, TC_Command::SWING, TC_Command::ROOM_TEMP, TC_Command::OUTDOOR_TEMP, TC_Command::SPECIAL_MODE};


  for (int i = 0 ; i < sizeof(initialQueries)/sizeof(TC_Command); i++){
    toshibaCarrierUART->sendQuery(initialQueries[i]); //Queue commands
  }

  while(!toshibaCarrierUART->isQueueEmpty()){
    toshibaCarrierUART->serialLoop();
  }
  
  //Continue read serial for 2s to clear all messages.
  unsigned long start = millis();
  while (millis() - start < 2000){
    toshibaCarrierUART->serialLoop(); 
  }

  onFirstQuerySuccess();

  return true;
}

void ToshibaCarrierController::onFirstQuerySuccess()
{ 
  this->currentStatus.modelName = toshibaCarrierUART->getModelName();
  firstSyncDone = true;
  lastNormalSync = millis();

  if (toshibaCarrierUART->isEnergySupport()){
    setupEnergyMeter();
  }

  readState();
}

bool ToshibaCarrierController::setupEnergyMeter(){
  _logger->println("Setup energy meter");

  if (timeStatus() == timeNotSet){
    _logger->println("Time not set");
    return false;
  }else if (!isConnected()){
    _logger->println("AC is not connected");
    return false;
  }else if (!isEnergySupport()){
    _logger->println("AC not support this function.");
    return false;
  }
  

  bool res = true;  
  res &= toshibaCarrierUART->setDateTime(now());
  delay(2000);
  
  // if (res){
  //   lastSyncLocalTime = millis();
  //   res &= toshibaCarrierUART->sendQuery(TC_Command::ENERGY_DAILY, true);
  //   lastEnergySync = millis();
  // }
  return res;
}

bool ToshibaCarrierController::parseResponse(ACResponse *response)
{

  return false;
}

bool ToshibaCarrierController::readState()
{
  _logger->println("** AC Status *****************************");
  _logger->println("\tModel Name: " + String(currentStatus.modelName));
  _logger->println("\tPower: " + String(TCPwrStateToStr(currentSettings.power)));
  _logger->println("\tMode: " + String(TCModeToStr(currentSettings.mode)));
  float degc = this->currentSettings.targetTemperature;
  float degf = degc * 1.8 + 32.0;
  _logger->println("\tTarget: " + String(degc, 1));
  _logger->println("\tFan: " + String(TCFanSpeedToStr(this->currentSettings.fanSpeed)));
  _logger->println("\tSwing: " + String(TCSwingToStr(this->currentSettings.swing)));
  _logger->println("\tPower SEL: " + String(TCPwrLevelToStr(this->currentSettings.powerLevel)));
  _logger->println("\tInside: " + String(this->currentStatus.roomTemperature, 1));
  _logger->println("\tOutside: " + String(this->currentStatus.outsideTemperature, 1));
  _logger->println("\tSpecial Mode: " + String(TCSpecialModeToStr(this->currentSettings.specialMode)));
  _logger->println("\tOff Timer: " + String(this->currentStatus.offTimerEnabled ? "Enabled" : "Disabled"));
  _logger->println("\tSelf clean: " + String(this->currentStatus.selfCleanRunning ? "Running" : "Not running"));
  _logger->println("\tEnergy: " + String(isEnergySupport() ? String(this->currentStatus.energyUsage) : "Not support"));
  _logger->println("\tWattage (est.): " + String(isEnergySupport() ? String(estimatedWattage) : "Not support"));
  _logger->println("******************************************\n");

  return true;
}

void ToshibaCarrierController::syncState(bool syncAll = false)
{

  toshibaCarrierUART->sendQuery(TC_Command::POWER_STATE);
  toshibaCarrierUART->sendQuery(TC_Command::ROOM_TEMP);
  toshibaCarrierUART->sendQuery(TC_Command::OUTDOOR_TEMP);

  if (syncAll)
  {
    toshibaCarrierUART->sendQuery(TC_Command::MODE);
    toshibaCarrierUART->sendQuery(TC_Command::TARGET_TEMP);
    toshibaCarrierUART->sendQuery(TC_Command::FAN);
    toshibaCarrierUART->sendQuery(TC_Command::POWER_SEL);
    toshibaCarrierUART->sendQuery(TC_Command::SWING);
    toshibaCarrierUART->sendQuery(TC_Command::SPECIAL_MODE);
  }
}

void ToshibaCarrierController::syncEnergy(){
    toshibaCarrierUART->sendQuery(TC_Command::ENERGY_DAILY); 
    toshibaCarrierUART->sendQuery(TC_Command::ENERGY_WEEKLY); 
    toshibaCarrierUART->sendQuery(TC_Command::ENERGY_MONTHLY); 
    toshibaCarrierUART->sendQuery(TC_Command::ENERGY_YEARLY); 
}

void ToshibaCarrierController::scanCommands()
{
  _logger->println("-- Scanning all commands --");
  for (uint8_t i = 128; i < 255; i++)
  {
    toshibaCarrierUART->sendQuery(static_cast<TC_Command>(i));
  }
  // _logger->println("-- Scan Done --");
}

bool ToshibaCarrierController::update(bool updateAll)
{

  toshibaCarrierUART->serialLoop();

  if (toshibaCarrierUART->isConnected())
  {
    //if disconnected, do the first sync first.
    if (!firstSyncDone){
      return getInitialData();
    }

    //Normal sync (for temp and power state)
    if (millis() - lastNormalSync > normalSyncInterval)
    {
      syncState();
      lastNormalSync = millis();
      readState();
    }

    if (toshibaCarrierUART->isEnergySupport() && millis() - lastEnergySync > ENERGY_SYNC_INTERVAL){
      
      if (millis()- lastSyncLocalTime > LOCAL_TIME_SYNC_INTERVAL_HR * 3600000UL){
          toshibaCarrierUART->setDateTime(now());
          lastSyncLocalTime = millis();
      }

      syncEnergy();
      lastEnergySync = millis();
    }

      //Force clear self-cleaning status after 31 mins
    if (isSelfCleanRunning() && millis() - selfCleanStartTime  > 31 * 60 * 1000){
      currentStatus.selfCleanRunning = false;
    }
    


    // debug
    if (debug)
    {
      if (millis() - lastScanAll > scanAllInterval)
      {
        scanCommands();
        lastScanAll = millis();
      }
    }
  }else{
    firstSyncDone = false;
  }

  return true;
}

// Getters and Setters for Power

void ToshibaCarrierController::setPowerSetting(bool setting)
{
  if (setting)
  {
    setPowerSetting(TC_PWR_STATE::ON);
    currentStatus.selfCleanRunning = false; //Force reset self-clean state
  }
  else
  {
    setPowerSetting(TC_PWR_STATE::OFF);
  }
}

void ToshibaCarrierController::togglePower()
{
  currentSettings.power = (currentSettings.power == TC_PWR_STATE::ON) ? TC_PWR_STATE::OFF : TC_PWR_STATE::ON;

  toshibaCarrierUART->sendCommand(TC_Command::POWER_STATE, static_cast<uint8_t>(currentSettings.power));
}

void ToshibaCarrierController::setPowerSetting(TC_PWR_STATE state)
{
  if (state == TC_PWR_STATE::OFF)
    lastSendOffTime = millis(); // Store off time to check if the pwr state bounce back to ON in case of self-cleaning.

  currentSettings.power = state;
  toshibaCarrierUART->sendCommand(TC_Command::POWER_STATE, static_cast<uint8_t>(state));
}

bool ToshibaCarrierController::getPowerSettingBool()
{
  return currentSettings.power == TC_PWR_STATE::ON;
}

TC_PWR_STATE ToshibaCarrierController::getPowerSetting()
{
  return currentSettings.power;
}

// Getters and Setters for Mode

TC_MODE ToshibaCarrierController::getModeSetting()
{
  return currentSettings.mode;
}

void ToshibaCarrierController::setModeSetting(TC_MODE mode)
{
  currentSettings.mode = mode;
  toshibaCarrierUART->sendCommand(TC_Command::MODE, static_cast<uint8_t>(mode));
}

// Getters and Setters for Target Temperature

int ToshibaCarrierController::getTargetTemperature()
{
  return currentSettings.targetTemperature;
}
void ToshibaCarrierController::setTargetTemperature(int targetTemperature)
{
  if (targetTemperature > MAX_TARGET_TEMP)
  {
    targetTemperature = MAX_TARGET_TEMP;
  }
  else if (targetTemperature < MIN_TARGET_TEMP)
  {
    targetTemperature = MIN_TARGET_TEMP;
  }

  currentSettings.targetTemperature = targetTemperature;
  toshibaCarrierUART->sendCommand(TC_Command::TARGET_TEMP, targetTemperature);
}

// Getters and Setters for Fan speed

TC_FAN_SPEED ToshibaCarrierController::getFanSpeed()
{
  return currentSettings.fanSpeed;
}

void ToshibaCarrierController::setFanSpeed(TC_FAN_SPEED fanSpeed)
{
  currentSettings.fanSpeed = fanSpeed;
  toshibaCarrierUART->sendCommand(TC_Command::FAN, static_cast<uint8_t>(fanSpeed));
}

// Getters and Setters for Swing
TC_SWING ToshibaCarrierController::getSwingSetting()
{
  return currentSettings.swing;
}

void ToshibaCarrierController::setSwingSetting(TC_SWING swing)
{
  currentSettings.swing = swing;
  toshibaCarrierUART->sendCommand(TC_Command::SWING, static_cast<uint8_t>(swing));
}

// Getters and Setters for Power level
TC_PWR_LEVEL ToshibaCarrierController::getPowerLevel()
{
  return currentSettings.powerLevel;
}

void ToshibaCarrierController::setPowerLevel(TC_PWR_LEVEL pwrLevel)
{
  currentSettings.powerLevel = pwrLevel;
  toshibaCarrierUART->sendCommand(TC_Command::POWER_SEL, static_cast<uint8_t>(pwrLevel));
}

// Getters and Setters for Special Mode
TC_SPECIAL_MODE ToshibaCarrierController::getSpecialMode()
{
  return currentSettings.specialMode;
}

void ToshibaCarrierController::setSpecialMode(TC_SPECIAL_MODE specialMode)
{
  currentSettings.specialMode = specialMode;
  toshibaCarrierUART->sendCommand(TC_Command::SPECIAL_MODE, static_cast<uint8_t>(specialMode));
}

void ToshibaCarrierController::setWiFiLED(TC_WIFI_LED ledMode,bool blocking )
{
  if (ledMode == currentSettings.wifiLED || !acLEDControlSupport)
    return;
  
  if (!toshibaCarrierUART->isConnected())
    return;
  
  currentSettings.wifiLED = ledMode;
  acLEDControlSupport = toshibaCarrierUART->sendCommand(TC_Command::WIFI_LED, static_cast<uint8_t>(ledMode),blocking);
}

// -------- Callback and etc.

void ToshibaCarrierController::setSettingsChangedCallback(SETTINGS_CHANGED_CALLBACK_SIGNATURE)
{
  this->settingsChangedCallback = settingsChangedCallback;
}

void ToshibaCarrierController::setStatusChangedCallback(STATUS_CHANGED_CALLBACK_SIGNATURE)
{
  this->statusChangedCallback = statusChangedCallback;
}

void ToshibaCarrierController::setEnergyChangedCallback(ENERGY_CHANGED_CALLBACK_SIGNATURE)
{
  this->energyChangedCallback = energyChangedCallback;
}


void ToshibaCarrierController::setACRequestAPModeCallback(AP_MODE_REQUEST_CALLBACK_SIGNATURE)
{
  this->apModeRequestCallback = apModeRequestCallback;
}

void ToshibaCarrierController::setRawCmdInCallback(RAW_CMD_IN_CALLBACK_SIGNATURE)
{
  this->rawCmdInCallback = rawCmdInCallback;
}

void ToshibaCarrierController::setLogger(Print *logger)
{
  _logger = logger;
  toshibaCarrierUART->setLogger(logger);
}

void ToshibaCarrierController::onStatusUpdate(uint8_t packetIdx, uint8_t command, uint8_t value)
{
  // Check packet idx at byte #4
  //  _logger->println("Incoming packet idx " + String(packetIdx) );
  // if (currentPacketIdx-1 == packetIdx){
  //   _logger->println("Already got this update, ignoring this packet.");
  //   return;
  // }else if( currentPacketIdx == packetIdx){
  //   //normal case
  //   currentPacketIdx ++;
  //   onQueryResponse(command, value);
  // }else{
  //   _logger->println("Packet IDX mismatch, re-sync all");
  //   getInitialData();
  //   currentPacketIdx = packetIdx;
  //   return;
  // }

  onQueryResponse(command, value);
}

void ToshibaCarrierController::onQueryResponse(uint8_t command, uint8_t value)
{
  _logger->println("Got response from command: 0x" + String(command, HEX) + " Value(Dec): " + String(value));

  TC_Command cmd = static_cast<TC_Command>(command);
  bool settingChanged = false;
  bool statusChanged = false;

  switch (cmd)
  {
  case TC_Command::POWER_STATE:

    if (millis() - lastSendOffTime < 5000 && static_cast<TC_PWR_STATE>(value) == TC_PWR_STATE::ON)
    {
      _logger->print("Ignore received ON state update since recently send OFF.");
      currentStatus.selfCleanRunning = true; // Assume it's entering self-clean mode.
      break;
    }
    if (static_cast<TC_PWR_STATE>(value) == TC_PWR_STATE::ON && isSelfCleanRunning())
    // if (static_cast<TC_PWR_STATE>(value) == TC_PWR_STATE::ON && isSelfCleanRunning() && selfCleanStartTime - millis() < 5000)
    {
      _logger->print("Ignore received ON state since currently do self cleaning");
      break;
    }

    //Force clear self-cleaning state
    if (static_cast<TC_PWR_STATE>(value) == TC_PWR_STATE::OFF && isSelfCleanRunning()){
      currentStatus.selfCleanRunning = false; 
    }

    _logger->print("Power State: ");
    _logger->println(TCPwrStateToStr(static_cast<TC_PWR_STATE>(value)));
    currentSettings.power = static_cast<TC_PWR_STATE>(value);
    settingChanged = true;
    break;

  case TC_Command::MODE:
    _logger->print("Mode: ");
    _logger->println(TCModeToStr(static_cast<TC_MODE>(value)));
    currentSettings.mode = static_cast<TC_MODE>(value);
    settingChanged = true;
    break;

  case TC_Command::POWER_SEL:
    _logger->print("Power Select: ");
    _logger->println(TCPwrLevelToStr(static_cast<TC_PWR_LEVEL>(value)));
    currentSettings.powerLevel = static_cast<TC_PWR_LEVEL>(value);
    settingChanged = true;
    break;

  case TC_Command::TARGET_TEMP:
    _logger->print("Target Temp: ");
    _logger->println(value);
    currentSettings.targetTemperature = value;
    settingChanged = true;
    break;

  case TC_Command::SWING:
    _logger->print("Swing: ");
    _logger->println(TCSwingToStr(static_cast<TC_SWING>(value)));
    currentSettings.swing = static_cast<TC_SWING>(value);
    settingChanged = true;
    break;

  case TC_Command::FAN:
    _logger->print("Fan Speed: ");
    _logger->println(TCFanSpeedToStr(static_cast<TC_FAN_SPEED>(value)));
    currentSettings.fanSpeed = static_cast<TC_FAN_SPEED>(value);
    settingChanged = true;
    break;

  case TC_Command::SPECIAL_MODE:
    _logger->print("Special Mode: ");
    _logger->println(TCSpecialModeToStr(static_cast<TC_SPECIAL_MODE>(value)));
    currentSettings.specialMode = static_cast<TC_SPECIAL_MODE>(value);
    settingChanged = true;
    break;

    // Current status

  case TC_Command::ROOM_TEMP:
    _logger->print("Room Temp: ");
    _logger->println(value);
    currentStatus.roomTemperature = value;
    statusChanged = true;
    break;

  case TC_Command::OUTDOOR_TEMP:
    _logger->print("Outdoor Temp: ");
    _logger->println(value);
    currentStatus.outsideTemperature = value;
    statusChanged = true;
    break;

  case TC_Command::OFF_TIMER_ENA:
    currentStatus.offTimerEnabled = static_cast<TC_OFF_TIMER_STATE>(value) == TC_OFF_TIMER_STATE::ON;
    _logger->print("Off Timer: ");
    _logger->println(currentStatus.offTimerEnabled ? "ENABLE" : "DISABLE");
    statusChanged = true;
    break;

  case TC_Command::SELF_CLEAN:

    if (static_cast<TC_SELF_CLEAN_STATE>(value) == TC_SELF_CLEAN_STATE::RUNNING)
    {
      _logger->println("Self clean is running.");
      currentSettings.power = TC_PWR_STATE::OFF;
      currentStatus.selfCleanRunning = true;
      settingChanged = true;
      selfCleanStartTime = millis();
    }
    else if (static_cast<TC_SELF_CLEAN_STATE>(value) == TC_SELF_CLEAN_STATE::OFF)
    {
      _logger->println("Self clean is stopped.");
      currentStatus.selfCleanRunning = false;
      settingChanged = true;
    }
    break;

  case TC_Command::ADAPTER_MODE:
      if (static_cast<TC_ADAPTER_MODE>(value) == TC_ADAPTER_MODE::AP_MODE){
        _logger->println("Set Wi-Fi Module to AP Mode.");
      }
      if(this->statusChangedCallback != nullptr)
        apModeRequestCallback();
      break;

  // case TC_Command::UNKNOWN_1:
  // {
  //     _logger->println("Receive mystery command 1");
  //     // std::vector<uint8_t> packet;
  //     // packet.insert(packet.end(), std::begin(responseHvacAskBack1), std::end(responseHvacAskBack1));
  //     // toshibaCarrierUART->sendPacket(packet); //TODO: this should not allow public call
  //     break;
  // }

  default:
    _logger->println("Unknown command");
    break;
  }

  if (this->statusChangedCallback != nullptr && statusChanged)
    this->statusChangedCallback();

  if (this->settingsChangedCallback != nullptr && settingChanged)
    this->settingsChangedCallback();

  if (this->rawCmdInCallback != nullptr)
    this->rawCmdInCallback(command, value);
}

void ToshibaCarrierController::onEnergyUpdate(uint8_t command, uint8_t* data, size_t size)
{
  // _logger->println("Got energy usage update = "+ String(energyUsage));

  // if (energyUsage != 0)
  // {
  //   currentStatus.energyUsage = energyUsage;
  //   this->statusChangedCallback();
  // }

  TC_Command energyType = static_cast<TC_Command>(command);

  if (energyType == TC_Command::ENERGY_DAILY){
    for (uint8_t i = 0; i < 24; i++){
      //Start at byte 21
      dailyEnergyUsage[i] = (data[21+(i*2) + 1] << 8U) | data[21+(i*2)];
    }
    printEnergyDaily();
    estimateWattage(getTotalDailyConsumption());
  }
  else if (energyType == TC_Command::ENERGY_WEEKLY){
    for (uint8_t i = 0; i < 7; i++){
      //Start at byte 21
      weeklyEnergyUsage[i] |= data[21+(i*4) + 3] << 24U;
      weeklyEnergyUsage[i] |= data[21+(i*4) + 2] << 16U;
      weeklyEnergyUsage[i] |= data[21+(i*4) + 1] << 8U;
      weeklyEnergyUsage[i] |= data[21+(i*4)];
    }
    printEnergyWeekly();

  }

  else if (energyType == TC_Command::ENERGY_MONTHLY){
    for (uint8_t i = 0; i < 31; i++){
      //Start at byte 21
      monthlyEnergyUsage[i] |= data[21+(i*4) + 3] << 24U;
      monthlyEnergyUsage[i] |= data[21+(i*4) + 2] << 16U;
      monthlyEnergyUsage[i] |= data[21+(i*4) + 1] << 8U;
      monthlyEnergyUsage[i] |= data[21+(i*4)];
    }
    printEnergyMonthly();

  }

  else if (energyType == TC_Command::ENERGY_YEARLY){
    for (uint8_t i = 0; i < 12; i++){
      //Start at byte 21
      yearlyEnergyUsage[i] |= data[21+(i*4) + 3] << 24U;
      yearlyEnergyUsage[i] |= data[21+(i*4) + 2] << 16U;
      yearlyEnergyUsage[i] |= data[21+(i*4) + 1] << 8U;
      yearlyEnergyUsage[i] |= data[21+(i*4)];
    }
    printEnergyYearly();
  }

  if (energyChangedCallback != nullptr) {
    energyChangedCallback(command);
  }


}

void ToshibaCarrierController::estimateWattage(unsigned int currrentEnergy){
  static unsigned int lastEnergy = 0;
  static unsigned long lastEnergyUpdate = 0;
  unsigned int wattage = 0;

  if (lastEnergy == 0 || lastEnergy > currrentEnergy){
    lastEnergy = currrentEnergy;
    lastEnergyUpdate = millis();
    return;
  }

  unsigned int energyIncrement = currrentEnergy - lastEnergy; // Wh
  unsigned long msDelta = millis() - lastEnergyUpdate;


  // Power (W) = (Energy increment in Wh) * (3600000 ms/h) / (msDelta)
  if (msDelta > 0 && energyIncrement > 0) {
    wattage = (energyIncrement * 3600000UL) / msDelta;
    estimatedWattage = wattage;
  }else if (energyIncrement == 0){
    estimatedWattage = 0;
  }

  lastEnergy = currrentEnergy;
  lastEnergyUpdate = millis();


}

void ToshibaCarrierController::printEnergyDaily(){
  _logger->println("--- Energy Daily ---");

  for (uint8_t i = 0; i < 24; i++){
    _logger->print("HR "+ String(i) +":\t");
    _logger->print(String(dailyEnergyUsage[i]) +"Wh\t\t");
    for (int j = 0; j < dailyEnergyUsage[i]/10; j++){
       _logger->print("|");
    }
    _logger->println();
  }
}

void ToshibaCarrierController::printEnergyWeekly(){
  _logger->println("--- Energy Weekly ---");

  for (uint8_t i = 0; i < 7; i++){
    _logger->print(String(dayShortStr(i+1)) + "\t");
    _logger->print(String(weeklyEnergyUsage[i]/1000) +"kWh\t");
    for (int j = 0; j < weeklyEnergyUsage[i]/1000; j++){
       _logger->print("|");
    }
    _logger->println();
  }
}

void ToshibaCarrierController::printEnergyMonthly(){
  _logger->println("--- Energy Monthly ---");

  for (uint8_t i = 0; i < 31; i++){
    _logger->print("Day "+ String(i+1) +":\t");
    _logger->print(String(monthlyEnergyUsage[i]/1000) +"kWh\t");
    for (int j = 0; j < monthlyEnergyUsage[i]/1000; j++){
       _logger->print("|");
    }
    _logger->println();
  }
}

void ToshibaCarrierController::printEnergyYearly(){
  _logger->println("--- Energy Yearly ---");

  for (uint8_t i = 0; i < 12; i++){
    _logger->print(String( monthShortStr(i+1)) + "\t");
    _logger->print(String(yearlyEnergyUsage[i]/1000) +"kWh\t");
    for (int j = 0; j < yearlyEnergyUsage[i]/1000; j++){
       _logger->print("|");
    }
    _logger->println();
  }
}


void ToshibaCarrierController::setSyncInterval(unsigned long syncIntervalMs)
{

  // Invalid range, use default value.
  if (syncIntervalMs < 15000 || syncIntervalMs >= 300000)
  {
    normalSyncInterval = NORMAL_SYNC_INTERVAL;
    return;
  }

  normalSyncInterval = syncIntervalMs;
}

// Get daily consumption (Wh) from 00:00 - 23:59
uint32_t ToshibaCarrierController::getTotalDailyConsumption(){
  uint32_t sum = 0;
  for (int i = 0; i < 24; i++){
    sum += dailyEnergyUsage[i];
  }
  return sum;
}

// Get weekly consumption (Wh) from Sat - Sun
uint32_t ToshibaCarrierController::getTotalWeeklyConsumption(){
  uint32_t sum = 0;
  for (int i = 0; i < 7; i++){
    sum += weeklyEnergyUsage[i];
  }
  return sum;
}

// Get monthly consumption (Wh) from 1st - 31st
uint32_t ToshibaCarrierController::getTotalMonthlyConsumption(){
  uint32_t sum = 0;
  for (int i = 0; i < 31; i++){
    sum += monthlyEnergyUsage[i];
  }
  return sum;
}

// Get yearly consumption (Wh) from Jan - Dec
uint32_t ToshibaCarrierController::getTotalYearlyConsumption(){
  uint32_t sum = 0;
  for (int i = 0; i < 12; i++){
    sum += yearlyEnergyUsage[i];
  }
  return sum;
}