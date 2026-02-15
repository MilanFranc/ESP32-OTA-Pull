#include "ESP32OTAPull.h"


ESP32OTAPull::ESP32OTAPull()
    : m_Action(UPDATE_AND_BOOT)
    , m_Board(ARDUINO_BOARD)
{
}

int ESP32OTAPull::CheckForOTAUpdate(const char* JSON_URL, const char* CurrentVersion, ActionType Action)
{
    CurrentVersion = (CurrentVersion == NULL) ? "" : CurrentVersion;

    HTTPClient http;
    ConfigureHTTPClient(http, JSON_URL);
    
    // Send HTTP GET request
    int httpResponseCode = http.GET();
    
    if (m_SerialDebug) {
        Serial.print("Got HTTP Response: ");
        Serial.println(httpResponseCode, DEC);
    }

    if (httpResponseCode != 200) {
        return httpResponseCode > 0 ? httpResponseCode : HTTP_FAILED;
    }

    // Get the raw and the decoded stream
    Stream& rawStream = http.getStream();
    
    // Parse response
    JsonDocument doc;
    
    // Parse JSON object (and intercept)
    //ReadLoggingStream loggingStream(rawStream, Serial);
    //DeserializationError error = deserializeJson(doc, loggingStream);
    
    // Parse JSON object
    DeserializationError error = deserializeJson(doc, rawStream);

    // Disconnect
    http.end();		

    if (error) {
        if (m_SerialDebug)  {
            Serial.print(F("deserializeJson() failed: "));
            Serial.println(error.f_str());
        }
        return JSON_PROBLEM;
    }

    String _Board    = m_Board.isEmpty() ? ARDUINO_BOARD : m_Board;
    String _Device   = m_Device.isEmpty() ? WiFi.macAddress() : m_Device;
    String _Config   = m_Config.isEmpty() ? "" : m_Config;
    bool foundProfile = false;

    if (m_SerialDebug) {

        Serial.println("Looking for a configuration that matches:");
        Serial.print("Board: ");    Serial.println(_Board);
        Serial.print("Version: ");  Serial.println(CurrentVersion);
        Serial.print("Device: ");   Serial.println(_Device);
    }

    // Step through the configurations looking for a match
    for (auto config : doc["Configurations"].as<JsonArray>())
    {
        String CBoard   = config["Board"].isNull() ? "" : (const char *)config["Board"];
        String CDevice  = config["Device"].isNull() ? "" : (const char *)config["Device"];
        m_CVersion      = config["Version"].isNull() ? "" : (const char *)config["Version"];
        String CConfig  = config["Config"].isNull() ? "" : (const char *)config["Config"];

        if ((CBoard.isEmpty() || CBoard == _Board) &&
            (CDevice.isEmpty() || CDevice == _Device) &&
            (CConfig.isEmpty() || CConfig == _Config))
        {
            if (m_CVersion.isEmpty() || m_CVersion > String(CurrentVersion) ||
                (m_DowngradesAllowed && m_CVersion != String(CurrentVersion))) {
                return Action == DONT_DO_UPDATE ? UPDATE_AVAILABLE : DoOTAUpdate(config["URL"], Action);
            }
            foundProfile = true;
        }
    }
    return foundProfile ? NO_UPDATE_AVAILABLE : NO_UPDATE_PROFILE_FOUND;
}


void ESP32OTAPull::ConfigureHTTPClient(HTTPClient& http, const char* url)
{
    m_UseHTTPS = strncmp(url, "https://", 8) == 0;
    if (m_UseHTTPS)
    {
        WiFiClientSecure* secureClient = new WiFiClientSecure();
        
        if (m_InsecureConnection)
        {
            secureClient->setInsecure();
            if (m_SerialDebug)
                Serial.println("HTTPS: Using insecure connection (no certificate verification)");
        }
        else if (m_RootCA != NULL)
        {
            secureClient->setCACert(m_RootCA);
            if (m_SerialDebug)
                Serial.println("HTTPS: Using provided root CA certificate");
        }
        else
        {
            // Use built-in root certificates if available
            secureClient->setInsecure(); // Fallback to insecure if no CA provided
            if (m_SerialDebug)
                Serial.println("HTTPS: No root CA provided, falling back to insecure connection");
        }
        
        // Set client certificate if provided
        if (m_ClientCert != NULL && m_ClientKey != NULL)
        {
            secureClient->setCertificate(m_ClientCert);
            secureClient->setPrivateKey(m_ClientKey);
            if (m_SerialDebug)
                Serial.println("HTTPS: Using client certificate authentication");
        }
        
        http.begin(*secureClient, url);
        
        // Note: WiFiClientSecure object will be managed by HTTPClient
        // and cleaned up when http.end() is called
    }
    else
    {
        http.begin(url);
    }
    
    http.useHTTP10(true);
}


int ESP32OTAPull::DoOTAUpdate(const char* URL, ESP32OTAPull::ActionType Action)
{
    HTTPClient http;
    ConfigureHTTPClient(http, URL);

    // Send HTTP GET request
    int httpResponseCode = http.GET();

    if (httpResponseCode == 200)
    {
        int totalLength = http.getSize();

        // this is required to start firmware update process
        if (!Update.begin(UPDATE_SIZE_UNKNOWN))
            return OTA_UPDATE_FAIL;

        // create buffer for read
        uint8_t buff[1280] = { 0 };

        // get tcp stream
        WiFiClient* stream = http.getStreamPtr();

        // read all data from server
        int offset = 0;
        while (http.connected() && offset < totalLength)
        {
            size_t sizeAvail = stream->available();
            if (sizeAvail > 0)
            {
                size_t bytes_to_read = min(sizeAvail, sizeof(buff));
                size_t bytes_read = stream->readBytes(buff, bytes_to_read);
                size_t bytes_written = Update.write(buff, bytes_read);
                if (bytes_read != bytes_written)
                {
                    // Serial.printf("Unexpected error in OTA: %d %d %d\n", bytes_to_read, bytes_read, bytes_written);
                    break;
                }
                offset += bytes_written;
                if (m_callback != nullptr)
                    m_callback(offset, totalLength);
            }
        }

        if (offset == totalLength)
        {
            Update.end(true);
            delay(1000);

            // Restart ESP32 to see changes
            if (m_Action == UPDATE_BUT_NO_BOOT)
                return UPDATE_OK;
            ESP.restart();
        }
        return WRITE_ERROR;
    }

    http.end();
    return httpResponseCode;
}

