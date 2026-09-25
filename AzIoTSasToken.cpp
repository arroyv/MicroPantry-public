#include "AzIoTSasToken.h"
#include <Arduino.h>
#include <az_result.h>
#include <mbedtls/base64.h>
#include <mbedtls/md.h>
#include <mbedtls/sha256.h>
#include <stdlib.h>
#include <time.h>

static uint32_t getUnixTime() { return (uint32_t)time(NULL); }

AzIoTSasToken::AzIoTSasToken(az_iot_hub_client* client, az_span deviceKey, az_span signatureBuffer, az_span sasTokenBuffer) {
  this->client = client;
  this->deviceKey = deviceKey;
  this->signatureBuffer = signatureBuffer;
  this->sasTokenBuffer = sasTokenBuffer;
  this->expirationUnixTime = 0;
  this->sasToken = AZ_SPAN_EMPTY;
}

int AzIoTSasToken::Generate(unsigned int expiryTimeInMinutes) {
  uint32_t now = getUnixTime();
  this->expirationUnixTime = now + (expiryTimeInMinutes * 60);
  
  // 1. Get the "Data to Sign" (URL + Expiry)
  uint8_t signature_data[512];
  az_span signature_span = az_span_create(signature_data, sizeof(signature_data));
  az_span out_signature;
  
  if (az_result_failed(az_iot_hub_client_sas_get_signature(
        this->client, 
        this->expirationUnixTime, 
        signature_span, 
        &out_signature))) {
    return 1;
  }

  // 2. Decode the Device Key (Base64 -> Binary)
  uint8_t key_binary[128];
  size_t key_binary_len;
  size_t key_b64_len = az_span_size(this->deviceKey);
  const unsigned char* key_b64_ptr = az_span_ptr(this->deviceKey);
  
  int decode_result = mbedtls_base64_decode(
      key_binary, sizeof(key_binary), &key_binary_len, 
      key_b64_ptr, key_b64_len);
      
  if (decode_result != 0) {
      Serial.println("Failed to decode Device Key (Base64)");
      return 1;
  }

  // 3. Encrypt: HMAC-SHA256 (Hash the Data using the Key)
  uint8_t encrypted_signature[32]; // SHA256 is always 32 bytes
  mbedtls_md_context_t ctx;
  mbedtls_md_type_t md_type = MBEDTLS_MD_SHA256;
  
  mbedtls_md_init(&ctx);
  mbedtls_md_setup(&ctx, mbedtls_md_info_from_type(md_type), 1);
  mbedtls_md_hmac_starts(&ctx, key_binary, key_binary_len);
  mbedtls_md_hmac_update(&ctx, az_span_ptr(out_signature), az_span_size(out_signature));
  mbedtls_md_hmac_finish(&ctx, encrypted_signature);
  mbedtls_md_free(&ctx);

  // 4. Base64 Encode the Encrypted Hash
  uint8_t b64_signature[128];
  size_t b64_signature_len;
  mbedtls_base64_encode(
      b64_signature, sizeof(b64_signature), &b64_signature_len, 
      encrypted_signature, 32);

  // 5. Generate Final SAS Token String
  size_t length = 0;
  char* buffer = (char*)az_span_ptr(this->sasTokenBuffer);
  size_t buffer_size = az_span_size(this->sasTokenBuffer);

  if (az_result_failed(az_iot_hub_client_sas_get_password(
        this->client, 
        this->expirationUnixTime, 
        az_span_create(b64_signature, b64_signature_len), 
        AZ_SPAN_EMPTY, 
        buffer, 
        buffer_size, 
        &length))) {
    return 1;
  }
  
  this->sasToken = az_span_create((uint8_t*)buffer, length);
  return 0;
}

bool AzIoTSasToken::IsExpired() { return (getUnixTime() >= (this->expirationUnixTime - 60)); }
az_span AzIoTSasToken::Get() { return this->sasToken; }