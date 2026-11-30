#include <NimBLEDevice.h>
//#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"

static const char* TAG = "BLE";

class ServerCallbacks : public NimBLEServerCallbacks {
    void onConnect(NimBLEServer* pServer, NimBLEConnInfo& connInfo) override {
        ESP_LOGI(TAG, "Client connected: %s", connInfo.getAddress().toString().c_str());
    }

    void onDisconnect(NimBLEServer* pServer, NimBLEConnInfo& connInfo, int reason) override {
        ESP_LOGI(TAG, "Client disconnected (%d), restarting advertising", reason);
        NimBLEDevice::startAdvertising();
    }
} serverCallbacks;

extern "C" void app_main(void) {
    NimBLEDevice::init("ESP32-NimBLE");

    NimBLEServer* pServer = NimBLEDevice::createServer();
    pServer->setCallbacks(&serverCallbacks);

    NimBLEService* pService = pServer->createService("180F");
    NimBLECharacteristic* pCharacteristic = pService->createCharacteristic(
        "2A19",
        NIMBLE_PROPERTY::READ | NIMBLE_PROPERTY::NOTIFY
    );
    pCharacteristic->setValue("Hello NimBLE");
    //pService->start();

    NimBLEAdvertising* pAdvertising = NimBLEDevice::getAdvertising();
    pAdvertising->setName("ESP32-NimBLE");
    pAdvertising->addServiceUUID(pService->getUUID());
    pAdvertising->enableScanResponse(true);
    pAdvertising->start();

    ESP_LOGI(TAG, "Advertising started");
    ESP_LOGI(TAG, "Lubie placki");

    while (true) {
        vTaskDelay(pdMS_TO_TICKS(1000));
    }
}
