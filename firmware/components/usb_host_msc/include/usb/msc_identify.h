#pragma once
// Anadido de SunPlay: que clase de unidad es, segun ella misma (SCSI INQUIRY y pagina VPD 0xB1).
#include <stdbool.h>
#include <stdint.h>
#include "usb/msc_host.h"
#ifdef __cplusplus
extern "C" {
#endif
typedef struct {
    bool removable;      // memoria o lector de tarjetas
    int rotation;        // 0 no lo dice, 1 sin partes moviles (SSD), 1025 o mas: vueltas por minuto (HDD)
    char vendor[9], product[17];
} msc_identity_t;
esp_err_t msc_host_identify(msc_host_device_handle_t device, msc_identity_t *out);
#ifdef __cplusplus
}
#endif
