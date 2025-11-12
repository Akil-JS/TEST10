/**
 * @file GSMManager.cpp
 * @brief GSM/GPRS connectivity manager implementation for VVM401 Vajra Volt
 * @version 1.0
 * @date 2024
 * 
 * Optimized for VVM401 Vajra Volt module with built-in power management
 * No external power control needed
 */

#include "GSMManager.h"

// Constructor
GSMManager::GSMManager() 
    : _modem(nullptr)
    , _client(nullptr)
    , _apn("")
    , _status(GSM_DISCONNECTED)
    , _initialized(false)
    , _debugEnabled(true)
    , _lastRetryTime(0)
    , _lastHealthCheck(0)
{
}

// Destructor
GSMManager::~GSMManager() {
    if (_client) {
        delete _client;
        _client = nullptr;
    }
    if (_modem) {
        delete _modem;
        _modem = nullptr;
    }
}

// Initialize GSM modem
bool GSMManager::init(const String& apn) {
    debugPrint("\n========================================");
    debugPrint("  GSM Manager Init - VVM401 Vajra Volt  ");
    debugPrint("========================================");
    
    if (_initialized) {
        debugPrint("[GSM] Already initialized");
        return true;
    }
    
    _apn = apn;
    _status = GSM_INITIALIZING;
    
    // Initialize Serial for GSM
    // VVM401 uses Serial1 on pins 26 (TX) and 27 (RX)
    SerialAT.begin(GSM_BAUD_RATE, SERIAL_8N1, GSM_RXD_PIN, GSM_TXD_PIN);
    delay(1000);
    
    debugPrint("[GSM] Serial interface initialized");
    debugPrint("[GSM] RX: GPIO27, TX: GPIO26, Baud: 115200");
    
    // VVM401 is always powered, no power pin toggle needed
    debugPrint("[GSM] VVM401 module powered (built-in management)");
    
    // Give module time to boot if just powered
    debugPrint("[GSM] Waiting for module boot...");
    delay(3000);
    
    // Create modem instance
    if (!_modem) {
        _modem = new TinyGsm(SerialAT);
    }
    
    // Create client instance
    if (!_client) {
        _client = new TinyGsmClient(*_modem);
    }
    
    debugPrint("[GSM] Testing modem response...");
    
    // Test modem with AT command
    int retry = 0;
    while (retry < 5) {  // Increased retries for VVM401
        SerialAT.println("AT");
        delay(500);
        
        if (SerialAT.available()) {
            String response = SerialAT.readString();
            debugPrint("[GSM] Response: " + response);
            
            if (response.indexOf("OK") >= 0) {
                debugPrint("[GSM] ✓ Modem is responding!");
                _initialized = true;
                _status = GSM_DISCONNECTED;
                debugPrint("========================================\n");
                return true;
            }
        }
        retry++;
        debugPrint("[GSM] Retry " + String(retry) + "/5...");
        delay(1000);
    }
    
    debugPrint("[ERROR] Modem not responding after 5 attempts");
    debugPrint("[INFO] Check VVM401 connections:");
    debugPrint("  - ESP32 GPIO27 → VVM401 RX");
    debugPrint("  - ESP32 GPIO26 → VVM401 TX");
    debugPrint("  - VVM401 power LED should be on");
    _status = GSM_ERR;
    debugPrint("========================================\n");
    return false;
}

// Power on the modem (Not needed for VVM401, but kept for compatibility)
void GSMManager::powerOn() {
    debugPrint("[GSM] Power on requested (VVM401 has built-in power)");
    debugPrint("[GSM] Module should already be powered");
    
    // VVM401 Vajra Volt has built-in power management
    // No external power pin control needed
    // Module is always powered when VIN is connected
    
    delay(2000); // Brief delay for stability
}

// Power off the modem
void GSMManager::powerOff() {
    debugPrint("[GSM] Power off requested...");
    
    if (_modem && _initialized) {
        // Send AT command to put modem in low power mode
        debugPrint("[GSM] Sending modem to sleep mode...");
        _modem->poweroff();
    }
    
    _status = GSM_DISCONNECTED;
    debugPrint("[GSM] Modem is in low power mode");
}

// Connect to network and GPRS
bool GSMManager::connect() {
    if (!_initialized) {
        debugPrint("[ERROR] GSM not initialized. Call init() first.");
        return false;
    }
    
    if (_status == GSM_CONNECTED) {
        debugPrint("[GSM] Already connected");
        return true;
    }
    
    debugPrint("\n========================================");
    debugPrint("     GSM Network Connection Start      ");
    debugPrint("========================================");
    
    // Restart modem for clean state
    debugPrint("[GSM] Restarting modem...");
    _status = GSM_INITIALIZING;
    
    if (!_modem->restart()) {
        debugPrint("[WARN] Modem restart command failed");
        debugPrint("[INFO] Continuing with connection attempt...");
    } else {
        debugPrint("[GSM] Modem restart successful");
    }
    delay(3000);
    
    // Get modem info
    String modemInfo = _modem->getModemInfo();
    if (modemInfo.length() > 0) {
        debugPrint("[GSM] Modem Info: " + modemInfo);
    } else {
        debugPrint("[WARN] Could not retrieve modem info");
    }
    
    // Get IMEI
    String imei = getIMEI();
    if (imei.length() > 0) {
        debugPrint("[GSM] IMEI: " + imei);
    }
    
    // Wait for network registration
    debugPrint("[GSM] Waiting for network registration...");
    debugPrint("[INFO] This may take 30-60 seconds...");
    _status = GSM_NETWORK_SEARCHING;
    
    if (!waitForNetwork(GSM_NETWORK_TIMEOUT)) {
        debugPrint("[ERROR] Network registration failed");
        debugPrint("[INFO] Possible causes:");
        debugPrint("  - SIM card not inserted properly");
        debugPrint("  - No signal coverage in area");
        debugPrint("  - SIM card needs activation");
        _status = GSM_ERR;
        debugPrint("========================================\n");
        return false;
    }
    
    _status = GSM_NETWORK_REGISTERED;
    debugPrint("[GSM] ✓ Network registered successfully!");
    
    // Get and display signal quality
    int signalQuality = getSignalQuality();
    int signalStrength = getSignalStrength();
    
    debugPrint("[GSM] Signal Quality: " + String(signalQuality) + "/31");
    debugPrint("[GSM] Signal Strength: " + String(signalStrength) + " dBm");
    
    if (signalQuality < 5 && signalQuality != 99) {
        debugPrint("[WARN] Signal quality is very poor!");
        debugPrint("[INFO] Consider relocating device for better signal");
    } else if (signalQuality < 10) {
        debugPrint("[INFO] Signal quality is acceptable");
    } else {
        debugPrint("[GSM] ✓ Good signal quality");
    }
    
    // Get operator name
    String operatorName = getOperator();
    if (!operatorName.isEmpty()) {
        debugPrint("[GSM] Operator: " + operatorName);
    } else {
        debugPrint("[WARN] Could not retrieve operator name");
    }
    
    // Connect to GPRS
    debugPrint("[GSM] Connecting to GPRS...");
    debugPrint("[GSM] APN: " + _apn);
    _status = GSM_GPRS_CONNECTING;
    
    if (!connectGPRS(GSM_GPRS_TIMEOUT)) {
        debugPrint("[ERROR] GPRS connection failed");
        debugPrint("[INFO] Possible causes:");
        debugPrint("  - Incorrect APN: " + _apn);
        debugPrint("  - Data plan not active on SIM");
        debugPrint("  - Carrier GPRS service issue");
        _status = GSM_ERR;
        debugPrint("========================================\n");
        return false;
    }
    
    debugPrint("[GSM] ✓ GPRS connected!");
    
    // Get IP address
    IPAddress localIP = getLocalIP();
    debugPrint("[GSM] Local IP: " + localIP.toString());
    
    _status = GSM_CONNECTED;
    debugPrint("========================================");
    debugPrint("   ✓ GSM Connection Established ✓");
    debugPrint("========================================\n");
    
    return true;
}

// Disconnect from network
void GSMManager::disconnect() {
    debugPrint("[GSM] Disconnecting from network...");
    
    if (_modem && _initialized && _modem->isGprsConnected()) {
        _modem->gprsDisconnect();
        debugPrint("[GSM] GPRS disconnected");
    }
    
    _status = GSM_DISCONNECTED;
    debugPrint("[GSM] Disconnected from network");
}

// Check if connected
bool GSMManager::isConnected() {
    if (!_modem || !_initialized) {
        return false;
    }
    
    return (_status == GSM_CONNECTED && 
            _modem->isNetworkConnected() && 
            _modem->isGprsConnected());
}

// Check connection health
bool GSMManager::checkConnection() {
    if (!_modem || !_initialized) {
        return false;
    }
    
    bool networkConnected = _modem->isNetworkConnected();
    bool gprsConnected = _modem->isGprsConnected();
    
    if (networkConnected && gprsConnected) {
        if (_status != GSM_CONNECTED) {
            debugPrint("[GSM] Connection restored");
            _status = GSM_CONNECTED;
        }
        return true;
    } else {
        if (_status == GSM_CONNECTED) {
            debugPrint("[WARN] Connection lost!");
            if (!networkConnected) {
                debugPrint("[INFO] Network registration lost");
            }
            if (!gprsConnected) {
                debugPrint("[INFO] GPRS connection lost");
            }
            _status = GSM_DISCONNECTED;
        }
        return false;
    }
}

// Get signal quality (0-31, 99=unknown)
int GSMManager::getSignalQuality() {
    if (!_modem || !_initialized) {
        return 99;
    }
    return _modem->getSignalQuality();
}

// Get signal strength in dBm
int GSMManager::getSignalStrength() {
    int csq = getSignalQuality();
    if (csq == 99 || csq == 0) {
        return 0; // Unknown
    }
    // Convert CSQ (0-31) to dBm (-113 to -51)
    // Formula: dBm = -113 + (CSQ * 2)
    return -113 + (csq * 2);
}

// Get operator name
String GSMManager::getOperator() {
    if (!_modem || !_initialized) {
        return "";
    }
    
    String op = _modem->getOperator();
    if (op.length() == 0) {
        debugPrint("[WARN] Could not get operator name");
    }
    return op;
}

// Get modem info
String GSMManager::getModemInfo() {
    if (!_modem || !_initialized) {
        return "Modem not initialized";
    }
    
    String info = _modem->getModemInfo();
    if (info.length() == 0) {
        return "VVM401 Vajra Volt (Info unavailable)";
    }
    return info;
}

// Get IMEI
String GSMManager::getIMEI() {
    if (!_modem || !_initialized) {
        return "";
    }
    
    String imei = _modem->getIMEI();
    if (imei.length() == 0) {
        debugPrint("[WARN] Could not retrieve IMEI");
    }
    return imei;
}

// Get local IP
IPAddress GSMManager::getLocalIP() {
    if (!_modem || !_initialized) {
        return IPAddress(0, 0, 0, 0);
    }
    
    if (!_modem->isGprsConnected()) {
        return IPAddress(0, 0, 0, 0);
    }
    
    return _modem->localIP();
}

// Get client for HTTP requests
TinyGsmClient* GSMManager::getClient() {
    return _client;
}

// Get current status
GSMStatus GSMManager::getStatus() {
    return _status;
}

// Get APN
String GSMManager::getAPN() {
    return _apn;
}

// Set APN
void GSMManager::setAPN(const String& apn) {
    _apn = apn;
    debugPrint("[GSM] APN updated to: " + apn);
}

// Try to connect (non-blocking)
bool GSMManager::tryConnect() {
    if (_status == GSM_CONNECTED) {
        return false; // Already connected
    }
    
    if (_apn.isEmpty()) {
        debugPrint("[ERROR] APN not configured");
        debugPrint("[INFO] Set APN using setAPN() before connecting");
        return false;
    }
    
    _lastRetryTime = millis();
    return connect();
}

// Update (call in loop)
void GSMManager::update() {
    unsigned long currentTime = millis();
    
    // Periodic health check (every 60 seconds when connected)
    if (_status == GSM_CONNECTED) {
        if (currentTime - _lastHealthCheck > 60000) {
            debugPrint("[GSM] Performing health check...");
            checkConnection();
            _lastHealthCheck = currentTime;
        }
    }
    
    // Auto-reconnect if disconnected and retry interval passed
    if (_status == GSM_DISCONNECTED || _status == GSM_ERR) {
        if (!_apn.isEmpty() && (currentTime - _lastRetryTime > GSM_RETRY_INTERVAL)) {
            debugPrint("[GSM] Auto-reconnect attempt...");
            tryConnect();
        }
    }
}

// Send AT command
bool GSMManager::sendATCommand(const String& command, String& response, unsigned long timeout) {
    if (!_initialized) {
        debugPrint("[ERROR] Cannot send AT command - modem not initialized");
        return false;
    }
    
    // Clear any pending data
    while (SerialAT.available()) {
        SerialAT.read();
    }
    
    debugPrint("[GSM] Sending: " + command);
    
    // Send command
    SerialAT.println(command);
    
    // Wait for response
    unsigned long startTime = millis();
    response = "";
    
    while (millis() - startTime < timeout) {
        if (SerialAT.available()) {
            char c = SerialAT.read();
            response += c;
            
            // Check for command completion
            if (response.indexOf("OK") >= 0 || response.indexOf("ERROR") >= 0) {
                debugPrint("[GSM] Response: " + response);
                return response.indexOf("OK") >= 0;
            }
        }
        delay(10);
    }
    
    debugPrint("[WARN] AT command timeout");
    return false;
}

// Enable/disable debug
void GSMManager::setDebug(bool enable) {
    _debugEnabled = enable;
    if (enable) {
        debugPrint("[GSM] Debug output enabled");
    }
}

// ============================================================================
// PRIVATE METHODS
// ============================================================================

// Wait for network registration
bool GSMManager::waitForNetwork(unsigned long timeout) {
    unsigned long startTime = millis();
    int dotCount = 0;
    
    while (!_modem->isNetworkConnected()) {
        if (millis() - startTime > timeout) {
            Serial.println(); // New line after dots
            return false;
        }
        
        // Print progress dots
        if (dotCount % 10 == 0) {
            Serial.print(".");
            dotCount = 0;
        }
        dotCount++;
        
        delay(1000);
    }
    Serial.println(); // New line after dots
    
    return true;
}

// Connect to GPRS
bool GSMManager::connectGPRS(unsigned long timeout) {
    unsigned long startTime = millis();
    int dotCount = 0;
    
    // Try to connect to GPRS
    debugPrint("[GSM] Initiating GPRS connection...");
    
    while (!_modem->gprsConnect(_apn.c_str(), "", "")) {
        if (millis() - startTime > timeout) {
            Serial.println(); // New line after dots
            return false;
        }
        
        // Print progress dots
        if (dotCount % 10 == 0) {
            Serial.print(".");
            dotCount = 0;
        }
        dotCount++;
        
        delay(1000);
    }
    Serial.println(); // New line after dots
    
    // Verify GPRS is actually connected
    if (!_modem->isGprsConnected()) {
        debugPrint("[ERROR] GPRS connect command succeeded but connection not established");
        return false;
    }
    
    return true;
}

// Debug print helper
void GSMManager::debugPrint(const String& message) {
    if (_debugEnabled) {
        Serial.println(message);
    }
}