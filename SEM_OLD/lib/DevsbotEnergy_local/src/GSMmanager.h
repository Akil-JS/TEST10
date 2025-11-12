/**
 * @file GSMManager.h
 * @brief GSM/GPRS connectivity manager for VVM401 Vajra Volt module
 * @version 1.0
 * @date 2024
 * 
 * This module handles GSM/GPRS connectivity using VVM401 Vajra Volt module
 * VVM401 has built-in power management - no external power control needed
 * Provides initialization, connection management, and HTTP client functionality
 */

#ifndef GSM_MANAGER_H
#define GSM_MANAGER_H

/**
 * @brief GSM Modem Configuration for VVM401 Vajra Volt
 * VVM401 uses A7672X chipset
 */
#define TINY_GSM_MODEM_A7672X    // VVM401 uses A7672X chipset
#define SerialAT Serial1
#define TINY_GSM_USE_GPRS true
#define TINY_GSM_RX_BUFFER 1024

#include <Arduino.h>
#include <TinyGsmClient.h>
#include <HTTPClient.h>



/**
 * @brief Hardware Pin Configuration for VVM401
 * VVM401 connects directly to ESP32 Serial1
 * No power pin needed - module has built-in power management
 */
#define GSM_RXD_PIN 27           // ESP32 RX pin connected to VVM401 TX
#define GSM_TXD_PIN 26           // ESP32 TX pin connected to VVM401 RX
#define GSM_BAUD_RATE 115200     // Serial communication baud rate

/**
 * @brief Timeout Constants
 */
#define GSM_POWER_ON_TIMEOUT 10000    // 10 seconds (not used for VVM401)
#define GSM_NETWORK_TIMEOUT 60000     // 60 seconds for network registration
#define GSM_GPRS_TIMEOUT 30000        // 30 seconds for GPRS connection
#define GSM_RETRY_INTERVAL 30000      // 30 seconds between retry attempts

/**
 * @brief GSM Connection Status Codes
 */
enum GSMStatus {
    GSM_DISCONNECTED = 0,
    GSM_INITIALIZING,
    GSM_NETWORK_SEARCHING,
    GSM_NETWORK_REGISTERED,
    GSM_GPRS_CONNECTING,
    GSM_CONNECTED,
    GSM_ERR
};

/**
 * @brief GSM Manager Class for VVM401 Vajra Volt
 * Handles all GSM/GPRS operations including initialization, connection, and HTTP requests
 * Optimized for VVM401 with built-in power management
 */
class GSMManager {
    public:
        GSMManager();
        ~GSMManager();
        bool init(const String& apn);
        void powerOn();
        void powerOff();
        bool connect();
        void disconnect();
        bool isConnected();
        bool checkConnection();
        int getSignalQuality();
        int getSignalStrength();
        String getOperator();
        String getModemInfo();
        String getIMEI();
        IPAddress getLocalIP();
        TinyGsmClient* getClient();
        GSMStatus getStatus();
        String getAPN();
        void setAPN(const String& apn);
        bool tryConnect();
        void update();
        bool sendATCommand(const String& command, String& response, unsigned long timeout = 1000);
        void setDebug(bool enable);

    private:
        TinyGsm* _modem;                    // Modem instance
        TinyGsmClient* _client;             // Client instance
        
        String _apn;                        // APN for GPRS
        GSMStatus _status;                  // Current status
        bool _initialized;                  // Initialization flag
        bool _debugEnabled;                 // Debug flag
        
        unsigned long _lastRetryTime;       // Last connection retry time
        unsigned long _lastHealthCheck;     // Last health check time
        bool waitForNetwork(unsigned long timeout);
        bool connectGPRS(unsigned long timeout);
        void debugPrint(const String& message);
};

#endif // GSM_MANAGER_H