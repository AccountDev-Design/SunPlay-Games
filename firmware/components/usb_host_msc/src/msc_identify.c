// Anadido de SunPlay. Solo lee. Las paginas VPD se piden unicamente a discos fijos que declaran SPC-3 o
// posterior: algunas memorias baratas se bloquean con ellas.
#include <string.h>
#include "msc_common.h"
#include "msc_scsi_bot.h"
#include "usb/msc_identify.h"

typedef struct __attribute__((packed)) {
    uint32_t signature, tag, data_length;
    uint8_t flags, lun, cbwcb_length, cdb[16];
} raw_cbw_t;
_Static_assert(sizeof(raw_cbw_t) == 31, "CBW");
extern esp_err_t bot_execute_command(msc_device_t *device, void *cbw, void *data, size_t size);

static esp_err_t inquiry(msc_device_t *d, bool vpd, uint8_t page, uint8_t *buf, uint8_t n)
{
    static uint32_t tag = 0x53500000;
    raw_cbw_t c = { .signature = 0x43425355, .tag = ++tag, .data_length = n, .flags = 0x80, .cbwcb_length = 6 };
    c.cdb[0] = 0x12, c.cdb[1] = vpd, c.cdb[2] = page, c.cdb[4] = n;
    memset(buf, 0, n);
    return bot_execute_command(d, &c, buf, n);
}
static void copy(char *to, const uint8_t *from, int n)
{
    int k = 0;
    for (int i = 0; i < n; ++i) to[i] = from[i] >= 32 && from[i] < 127 ? (char)from[i] : ' ';
    for (k = n; k > 0 && to[k - 1] == ' '; --k) {}
    to[k] = 0;
}
esp_err_t msc_host_identify(msc_host_device_handle_t device, msc_identity_t *out)
{
    msc_device_t *d = (msc_device_t *)device;
    uint8_t b[64];
    memset(out, 0, sizeof *out);
    esp_err_t e = inquiry(d, false, 0, b, 36);
    if (e != ESP_OK) return e;
    out->removable = b[1] >> 7;
    copy(out->vendor, b + 8, 8), copy(out->product, b + 16, 16);
    if (out->removable || (b[2] < 5)) return ESP_OK;
    // Una pagina mas corta que lo pedido da "residuo" en la respuesta: lo que vale es el contenido
    inquiry(d, true, 0x00, b, 36);
    if (b[1] != 0 || b[2] != 0) return ESP_OK;
    bool has = false;
    for (int i = 0; i < b[3] && i < 32; ++i) has |= b[4 + i] == 0xB1;
    if (!has) return ESP_OK;
    inquiry(d, true, 0xB1, b, 64);
    if (b[1] == 0xB1) out->rotation = b[4] << 8 | b[5];
    return ESP_OK;
}
