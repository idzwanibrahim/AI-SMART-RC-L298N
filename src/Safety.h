#pragma once
#include <WiFi.h>
#include <ESPAsyncWebServer.h>

class Safety {
public:
    Safety(AsyncWebServer* server, unsigned long checkIntervalMs = 5000)
      : _server(server), _checkInterval(checkIntervalMs),
        _lastCheck(0), _wasConnected(false) {}

    void handle() {
        unsigned long now = millis();
        if (now - _lastCheck >= _checkInterval) {
            _lastCheck = now;
            checkReconnect();
        }
    }

private:
    AsyncWebServer* _server;
    unsigned long _checkInterval;
    unsigned long _lastCheck;
    bool _wasConnected;

    void checkReconnect() {
        if (WiFi.status() != WL_CONNECTED) {
            if (_wasConnected) {
                Serial.println("Wi-Fi disconnected! Attempting reconnect...");
                _wasConnected = false;
            }

            WiFi.reconnect();

            unsigned long start = millis();
            while (WiFi.status() != WL_CONNECTED && millis() - start < 10000) {
                delay(250);
                Serial.print(".");
            }

            if (WiFi.status() == WL_CONNECTED) {
                Serial.println();
                Serial.print("Reconnected. IP: ");
                Serial.println(WiFi.localIP());
                restartServer();
                _wasConnected = true;
            } else {
                Serial.println("\nFailed to reconnect. Will retry next cycle.");
            }
        } else {
            _wasConnected = true;
        }
    }

    void restartServer() {
        if (_server) {
            _server->end();
            _server->begin();
            Serial.println("Server restarted after Wi-Fi reconnect.");
        }
    }
};
