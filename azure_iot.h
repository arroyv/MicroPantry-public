#ifndef AZURE_IOT_H
#define AZURE_IOT_H

#include "globals.h"
#include <WiFiClientSecure.h>
#include <PubSubClient.h>
#include <az_iot_hub_client.h>
#include "AzIoTSasToken.h"

// --- EXTERN DECLARATIONS (Shared Variables) ---
extern PubSubClient mqtt_client;

// --- FUNCTION PROTOTYPES ---
void connectToAzure();
bool ensureAzureConnected();
void disconnectAzure();
void sendAzureTelemetry(bool isEvent = false);

#endif