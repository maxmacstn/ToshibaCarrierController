/*
  ToshibaCarrierUART - Toshiba and Carrier HVAC communication library via Serial Port (CN21, CN22)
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

#include "ToshibaCarrierUART.h"

#define TAG "ToshibaCarrierUART"

String getHEXformatted(uint8_t *bytes, size_t len)
{
  String res;
  char buf[5];
  for (size_t i = 0; i < len; i++)
  {
    if (i > 0)
      res += ':';
    sprintf(buf, "%02X", bytes[i]);
    res += buf;
  }
  return res;
}

//------------------ ToshibaCarrierUART Class functions -----------------

ToshibaCarrierUART::ToshibaCarrierUART()
{
  _logger = &_nullLogger;
}

void ToshibaCarrierUART::setSerial(HardwareSerial *hardwareSerial)
{
  this->_serial = hardwareSerial;
}

bool ToshibaCarrierUART::setup()
{
  _logger->println("Setting up ToshibaCarrierUART");

  if (_serial == nullptr)
    return false;
  


  #if defined(__WIFIKITSAMD__)
    _serial->end();
    delay(100);
    _serial->begin(BAUD_RATE, SERIAL_CONFIG);
    _serial->setTimeout(SERIAL_TIMEOUT);
    pinPeripheral(10, PIO_SERCOM);
    pinPeripheral(11, PIO_SERCOM);
  # else
    _serial->begin(BAUD_RATE, SERIAL_CONFIG);
    _serial->setTimeout(SERIAL_TIMEOUT);
  # endif


  if (!connect())
  {
    return false;
  }

  return true;
}

bool ToshibaCarrierUART::connect()
{
  _logger->println("Connecting to HVAC..");
  lastConnectAttempTime = millis();
  bool res = true;

  //Handshake 0 - 7 
  for (int i = 0; i < 8; i++)
  {

    if(i == 0){
      for (int j = 0; j < 5; j++){
        sendPacket(handshakeData[i]);
        res = validateHandshake(i);  //try to send 1st handshake 5 times, each 2s apart.
        if (res){
          break;
        }
        delay(2000);
      }

      if (!res){
        return false;   //if first command failed, do not proceed.
      }
    }
    else if (i == 2)
    {
      sendPacket(handshakeData[2]);
      res &= validateHandshake(2);      // HVAC response.

      //88ms later, HVAC ask the module back.
      res &= validateHandshake(2);      // Check the incoming message.
      sendPacket(handshakeData[3]);     // Send response.
      delay(100);
      i++;
      continue;
    }
    else
    {
      sendPacket(handshakeData[i]);
      res &= validateHandshake(i);
    }
  }
  
  // Warning: after handshake, HVAC may send unknown message. Using blocking read may cause problem.

  // If anything else, clear all buffer.
  // delay(3000);
  // clearBuff(); //Clear the unknown incoming message

  if (res)
  {
    _logger->println("HVAC Connection SUCCESS!");
    connected = true;
    readErrorCounter = 0;
    return true;
  }
  else
  {
    _logger->println("HVAC Connection FAILED!");
    connected = false;
    return false;
  }
}

bool ToshibaCarrierUART::setDateTime(time_t t){

  std::vector<uint8_t> packet = createSetDateTimePacket(year(t), month(t), day(t), hour(t), minute(t), second(t), weekday(t));
  sendPacket(packet);

  bool res = readBlocking();

  delay(5000);
  clearBuff();
  return  res;

}

// Send packet immediately
size_t ToshibaCarrierUART::sendPacket(std::vector<uint8_t> packet)
{
  uint8_t packetBuff[255];
  uint8_t packetLen = packet.size();

  if (packetLen > 255)
  {
    return 0;
  }
  memcpy(packetBuff, &packet[0], packetLen); // Copy data
  _logger->println("Send >> " + getHEXformatted(packetBuff, packetLen));
  lastSendTime = millis();

  return _serial->write(packetBuff, packetLen); // Send packet
}

bool ToshibaCarrierUART::validateHandshake(uint8_t handshakeIndex)
{

  String packet;
  uint8_t buff[255];
  size_t size;

  if (handshakeIndex == 0 || handshakeIndex == 2  || handshakeIndex == 3 || handshakeIndex == 4 || handshakeIndex == 6 || handshakeIndex == 7)
  {
    size = _serial->readBytes(buff, 10);
  }else if (handshakeIndex == 1){
    size = _serial->readBytes(buff, 8);
  }
  else
  {
    packet = _serial->readString();
    size = packet.length();
    memcpy(buff, packet.c_str(), size);
  }

  _logger->println("RECV << " + getHEXformatted(buff, size));
  if (!size)
  {
    _logger->println("Handshake response failed: Empty data.");
    return false; // Empty data
  }

  if (buff[0] != STX)
  {
    _logger->println("Handshake response failed: Wrong start byte");
    return false; // Wrong start byte
  }

  uint8_t crc = getChecksum(buff, size - 1);

  if (buff[size - 1] != crc)
  {
    _logger->println("Handshake response failed: Wrong CRC");
    return false; // Wrong checksum
  }

  if (handshakeIndex == 5){   //Store ac info
    acInfoResponse = getHEXformatted(buff, size);
    acInfoResponse.replace(":", "");
    modelName = "";
    for (uint8_t i = 181; i < 201; i++){
      if (buff[i] == 0x20 || buff[i] == 0x00 )
        break;
      modelName+= char(buff[i]);
    }

    //Check energy reporting support.
    energySupport = (buff[173] == 0x01) && (buff[174] == 0x01); 
  }

  return true;
}

// Calculate the checksum (Byte #0 to last byte (excluding checksum byte)
uint8_t ToshibaCarrierUART::getChecksum(uint8_t *bytes, uint8_t len)
{
  uint8_t checksum = 0;
  for (uint8_t i = 1; i < len; i++)
  {
    checksum += bytes[i];
  }
  return 256 - checksum;
}

// Calculate the checksum (Byte #0 to last byte (excluding checksum byte)
uint8_t ToshibaCarrierUART::getChecksum(std::vector<uint8_t> data)
{
  uint8_t checksum = 0;
  for (uint8_t i = 1; i < data.size(); i++)
  {
    checksum += data.at(i);
  }
  return 256 - checksum;
}

std::vector<uint8_t> ToshibaCarrierUART::createCommandPacket(TC_Command command, uint8_t value)
{
  std::vector<uint8_t> packet;
  packet.insert(packet.end(), commandPacketHeader, commandPacketHeader + sizeof(commandPacketHeader));
  packet.push_back(static_cast<uint8_t>(command));
  packet.push_back(value);
  packet.push_back(getChecksum(packet));
  return packet;
}

std::vector<uint8_t> ToshibaCarrierUART::createQueryPacket(TC_Command command)
{
  std::vector<uint8_t> packet;
  packet.insert(packet.end(), queryPacketHeader, queryPacketHeader + sizeof(queryPacketHeader));
  packet.push_back(static_cast<uint8_t>(command));
  packet.push_back(getChecksum(packet));
  return packet;
}


std::vector<uint8_t> ToshibaCarrierUART::createSetDateTimePacket(uint32_t year, uint8_t month, uint32_t day, uint8_t hour, uint8_t minute, uint8_t second, uint8_t DoW) //Sunday = 1
{
  std::vector<uint8_t> packet;
  packet.insert(packet.end(), setTimePacketHeader, setTimePacketHeader + sizeof(setTimePacketHeader));
  packet.push_back((year-2000) + 100);
  packet.push_back(month-1);
  packet.push_back(day);
  packet.push_back(hour);
  packet.push_back(minute);
  packet.push_back(second);
  packet.push_back(DoW - 1);  //Sunday = 0
  packet.push_back(0x00);   
  packet.push_back(0x00);
  for (int i = 0; i< 224; i++){
      packet.push_back(0xFF);
  }
  packet.push_back(getChecksum(packet));
  return packet;
}


void ToshibaCarrierUART::enqueueCommand(ToshibaCarrierCommand command)
{
  if (pendingCommandQueue.size() > 20){
    _logger->println("Error enqueuing command, queue full.");
    return;
  }
  pendingCommandQueue.push(command);
}

void ToshibaCarrierUART::serialLoop()
{

  // Send task
  if (!connected && millis() - lastConnectAttempTime > MIN_RECONNECT_DELAY){
    if (!connect()){
      
      // if (millis() - lastConnectAttempTime > 10 * 60 *1000){  //Try restart if exceed 10 minutes
      //   esp_restart();
      // }

      return;   //Connection still failed.
    }
  }

  if (!pendingCommandQueue.empty() && !readPending && (millis() - lastSendTime > MIN_SEND_DELAY))
  {
    // Ready to send
    sendPacket(pendingCommandQueue.front().payload);
    pendingCommandQueue.pop();
    readPending = true; // Wait for ACK message
  }


  // Read task
  static uint8_t buff[255];
  static size_t idx = 0;
  static unsigned long packet_start_time = 0;
  bool readError = false;
  static size_t expectedLength = 0;

  if (readPending)
  {
    if (millis() - lastSendTime > SERIAL_TIMEOUT)
    {
      _logger->println("Read Error, timeout waiting for response message");
      readError = true;
    }
  }

  if (millis() - packet_start_time > SERIAL_TIMEOUT && idx != 0)
  {
    _logger->println("Read Error, incoming packet does not complete in time");
    readError = true;
  }

  while (_serial->available() && idx < sizeof(buff))
  {
    char c = _serial->read();
    buff[idx] = c;
    // _logger->println("IN: IDX " + String(idx) + " " + String(c, HEX));

    // Check incoming packet

    // Byte 0 : Always STX (0x02)
    if (idx == 0 && c != STX)
    {
      _logger->println("Read Error, invalid STX");
      readError = true;
    }
    else if (idx == 0)
    {
      packet_start_time = millis();
    }

    // Byte 1: Always 0x00
    if (idx == 1 && c != 0x00)
    {
      _logger->println("Read Error, invalid byte 1");
      readError = true;
    }

    // Byte 2: Always 0x03
    if (idx == 2 && c != 0x03)
    {
      _logger->println("Read Error, invalid byte 2");
      readError = true;
    }

    // Byte 6: Expected length
    if (idx == 6)
    {
      expectedLength = c + 8; // Prefix + Data + CRC
    }

    // Last packet received
    if (idx > 6 && idx == expectedLength - 1)
    {
      if (c != getChecksum(buff, idx))
      {
        _logger->println("Read Error, incorrect checksum");
        readError = true;
      }
      else  //Read success
      {
        processIncomingPacket(buff, expectedLength);
        memset(buff, 0, 255);
        idx = 0;
        readPending = false;
        readError = 0;
        break;
      }
    }

    idx++;
  }

  if (readError)
  {
    _logger->println("Read error " + String(readErrorCounter));
    memset(buff, 0, 255);
    idx = 0;
    expectedLength = 0;
    readPending = false;
    readErrorCounter++;
    clearBuff();
    
    // Uncomment after debug done
    if (readErrorCounter >5){
      connected = false;
    }
    // if (readErrorCounter >50){
    //   esp_restart();
    // }
  }
}

bool ToshibaCarrierUART::processIncomingPacket(uint8_t *packet, size_t size)
{
  _logger->println("RECV OK << " + getHEXformatted(packet, size));
  readErrorCounter = 0;

  if (size == 17)
  {
    if (memcmp(packet, queryPacketResponseHeader, sizeof(queryPacketResponseHeader)) == 0)
    {
      // _logger->println("Got response back from the query");
      if (this->receivedQueryCallback != nullptr)
      {
        this->receivedQueryCallback(packet[14], packet[15]);
      }
      return true;
    }
  }
  // else if (size == 15)
  else if (size >= 15 && memcmp(packet, stateUpdateHeader, 4) == 0)
  {
    // if (memcmp(packet, stateUpdateHeader, 4) == 0 && memcmp(&packet[5], &stateUpdateHeader[5], 7) == 0)
  
      _logger->println("Got AC State Update");
      sendReceivedUpdateACK(packet[4]);
      if (this->receivedStateUpdateCallback != nullptr)
      {
        this->receivedStateUpdateCallback(packet[4], packet[12], packet[13]);
      }
      return true;
    
  }else if (size == 16){
    if (memcmp(packet, commandPacketAckHeader, 14) == 0){
      _logger->println("Got command ACK");
      return true;
    }
  }else if (size == 70 && packet[14] == static_cast<uint8_t>(TC_Command::ENERGY_DAILY)){  //energy by day.
      _logger->println("Got Daily Energy");
      if (receivedEnergyUpdateCallback != nullptr){
        this->receivedEnergyUpdateCallback(packet[14], packet, size);
      }
      return true;
    }
  else if (size == 50 && packet[14] == static_cast<uint8_t>(TC_Command::ENERGY_WEEKLY)){  //energy by week.
      _logger->println("Got Weekly Energy");
      this->receivedEnergyUpdateCallback(packet[14], packet, size);
      return true;
  }else if (size == 146 && packet[14] == static_cast<uint8_t>(TC_Command::ENERGY_MONTHLY)){  //energy by month.
      _logger->println("Got Monthly Energy");
      this->receivedEnergyUpdateCallback(packet[14], packet, size);
      return true;
  }else if (size == 70 && packet[14] == static_cast<uint8_t>(TC_Command::ENERGY_YEARLY)){  //energy by year.
      _logger->println("Got Yearly Energy");
      this->receivedEnergyUpdateCallback(packet[14], packet, size);
      return true;
  }

  _logger->println("Response valid but unknown.");
  return false;
}

void ToshibaCarrierUART::sendReceivedUpdateACK(uint8_t packet_idx){
  std::vector<uint8_t> packet;
  packet.insert(packet.end(), std::begin(receivedUpdateACK), std::end(receivedUpdateACK));
  packet[4] = packet_idx;
  packet.push_back(getChecksum(packet));
  sendPacket(packet);
}

//Send command, either immediately (blocking), or queuing.  
bool ToshibaCarrierUART::sendCommand(TC_Command command, uint8_t value, bool blocking)
{
  std::vector<uint8_t> packet = createCommandPacket(command, value);

  if (!blocking)
  {
    _logger->println("Adding command to queue, pending command = "+ String(pendingCommandQueue.size()));
    pendingCommandQueue.push(ToshibaCarrierCommand{.payload = packet, .delay = 100});
    return true;
  }

  sendPacket(packet);
  return readBlocking();
}

bool ToshibaCarrierUART::sendQuery(TC_Command command, bool blocking)
{
  std::vector<uint8_t> packet = createQueryPacket(command);

  _logger->println("Query cmd: " + String(static_cast<uint8_t>(command)));

  if (!blocking)
  {
    pendingCommandQueue.push(ToshibaCarrierCommand{.payload = packet, .delay = 100});
    return true;
  }

  sendPacket(packet);
  return readBlocking();
}

bool ToshibaCarrierUART::readBlocking()
{

  String packet;
  uint8_t buff[255];
  size_t size;
  bool readError = false;

  packet = _serial->readString();
  size = packet.length();
  memcpy(buff, packet.c_str(), size);
  _logger->println("Incoming = " + getHEXformatted(buff, size));

  if (size == 0)
  {
    _logger->println("No response");
    return false;
  }

  if (buff[0] != STX)
  {
    _logger->println("Read Error, invalid STX");
    readError = true;
  }

  // Byte 1: Always 0x00
  if (buff[1] != 0x00)
  {
    _logger->println("Read Error, invalid byte 1");
    readError = true;
  }

  // Byte 2: Always 0x03
  if (buff[2] != 0x03)
  {
    _logger->println("Read Error, invalid byte 2");
    readError = true;
  }

  // Byte 6: Expected length TBC fix this
  if (size != buff[6] + 8)
  {
    if (size < buff[6] + 8){
      _logger->println("Read Error, size less than expected");
      readError = true;
    }else if (size > buff[6] + 8){
      _logger->println("Read Error, size more than expected, process first half.");
      return processIncomingPacket(buff, buff[6] + 8) && processIncomingPacket(&buff[buff[6] + 8], size - buff[6] + 8) ;
    }
  }

  // Check CRC
  if (buff[size - 1] != getChecksum(buff, size - 1))
  {

    _logger->println("Read Error, incorrect checksum");
    readError = true;
  }

  if (readError){
    delay(2000);
    clearBuff();
    return false;
  }

  return processIncomingPacket(buff, size);
}

void ToshibaCarrierUART::clearBuff(){
  _serial->flush();
  while (_serial->available() > 0)
  {
    _serial->read();
  }
  
}