/*
ESP32-OTA-Pull - a library for doing "pull" based OTA ("Over The Air") firmware
updates, where the image updates are posted on the web.

MIT License

Copyright (c) 2022-3 Mikal Hart

Permission is hereby granted, free of charge, to any person obtaining a copy
of this software and associated documentation files (the "Software"), to deal
in the Software without restriction, including without limitation the rights
to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
copies of the Software, and to permit persons to whom the Software is
furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in all
copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
SOFTWARE.
*/

#pragma once
#include <HTTPClient.h>
#include <ArduinoJson.h>
#include <Update.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>

class ESP32OTAPull
{
public:
    enum ActionType {
        DONT_DO_UPDATE,
        UPDATE_BUT_NO_BOOT,
        UPDATE_AND_BOOT
    };

    // Return codes from CheckForOTAUpdate
    enum ErrorCode {
        UPDATE_AVAILABLE = -3,
        NO_UPDATE_PROFILE_FOUND = -2,
        NO_UPDATE_AVAILABLE = -1,
        UPDATE_OK = 0,
        HTTP_FAILED = 1,
        WRITE_ERROR = 2,
        JSON_PROBLEM = 3,
        OTA_UPDATE_FAIL = 4
    };

    typedef void (*OTAPullUpdateProgressCallback)(int offset, int totallength);

public:
    ESP32OTAPull();

    /// @brief Set the root CA certificate for HTTPS connections
    /// @param rootCA PEM-formatted root CA certificate string
    /// @return The current ESP32OTAPull object for chaining
    ESP32OTAPull& SetRootCA(const char* rootCA)
    {
        m_RootCA = rootCA;
        m_InsecureConnection = false;
        return *this;
    }

    /// @brief Set client certificate and private key for mutual TLS authentication
    /// @param clientCert PEM-formatted client certificate string
    /// @param clientKey PEM-formatted private key string
    /// @return The current ESP32OTAPull object for chaining
    ESP32OTAPull& SetClientCertificate(const char* clientCert, const char* clientKey)
    {
        m_ClientCert = clientCert;
        m_ClientKey = clientKey;
        return *this;
    }

    /// @brief Enable insecure HTTPS connections (skip certificate verification)
    /// @param insecure true to skip certificate verification (NOT RECOMMENDED for production)
    /// @return The current ESP32OTAPull object for chaining
    ESP32OTAPull& SetInsecure(bool insecure = true)
    {
        m_InsecureConnection = insecure;
        if (insecure) {
            m_RootCA = nullptr; // Clear root CA when using insecure mode
        }
        return *this;
    }

    /// @brief Return the version string of the binary, as reported by the JSON
    /// @return The firmware version
    String GetVersion() const
    {
        return m_CVersion;
    }

    /// @brief Override the default "Device" id (MAC Address)
    /// @param device A string identifying the particular device (instance) (typically e.g., a MAC address)
    /// @return The current ESP32OTAPull object for chaining
    ESP32OTAPull& OverrideDevice(const char* device)
    {
        m_Device = device;
        return *this;
    }

    /// @brief Override the default "Board" value of ARDUINO_BOARD
    /// @param board A string identifying the board (class) being targeted
    /// @return The current ESP32OTAPull object for chaining
    ESP32OTAPull& OverrideBoard(const char* board)
    {
        m_Board = board;
        return *this;
    }

    /// @brief Specify a configuration string that must match any "Config" in JSON
    /// @param config An arbitrary string showing the current configuration
    /// @return The current ESP32OTAPull object for chaining
    ESP32OTAPull& SetConfig(const char* config)
    {
        m_Config = config;
        return *this;
    }

    /// @brief Specify whether downgrades (posted version is lower) are allowed
    /// @param allow_downgrades true if downgrades are allowed
    /// @return The current ESP32OTAPull object for chaining
    ESP32OTAPull& AllowDowngrades(bool allow_downgrades)
    {
        m_DowngradesAllowed = allow_downgrades;
        return *this;
    }

    /// @brief Specify a callback function to monitor update progress
    /// @param callback Pointer to a function that is called repeatedly during update
    /// @return The current ESP32OTAPull object for chaining
    ESP32OTAPull& SetCallback(OTAPullUpdateProgressCallback callback)
    {
        m_callback = callback;
        return *this;
    }

    /// @brief Enable extra debugging output on Serial if required.
    void EnableSerialDebug()
    {
        m_SerialDebug = true;
    }

    /// @brief The main entry point for OTA Update
    /// @param JSON_URL The URL for the JSON filter file
    /// @param CurrentVersion The version # of the current (i.e. to be replaced) sketch
    /// @param ActionType The action to be performed.  May be any of DONT_DO_UPDATE, UPDATE_BUT_NO_BOOT, UPDATE_AND_BOOT (default)
    /// @return ErrorCode or HTTP failure code (see enum above)
    int CheckForOTAUpdate(const char* JSON_URL, const char* CurrentVersion, ActionType Action = UPDATE_AND_BOOT);

private:    
    void ConfigureHTTPClient(HTTPClient& http, const char* url);

    int DoOTAUpdate(const char* URL, ActionType Action);

private:
    OTAPullUpdateProgressCallback m_callback{ nullptr };
    ActionType m_Action;
    String m_Board;
    String m_Device;
    String m_Config;
    String m_CVersion;
    bool m_DowngradesAllowed{ false };
    bool m_SerialDebug{ false };
    
    // HTTPS/SSL configuration
    const char* m_RootCA{ nullptr };
    const char* m_ClientCert{ nullptr };
    const char* m_ClientKey{ nullptr };
    bool m_InsecureConnection{ false };
    bool m_UseHTTPS{ false };
};
