// Ejecuta en el PC el controlador de puertos REAL (firmware/components/usb/src/ext_port.c) contra un
// concentrador simulado de tres puertos con interruptores. No sustituye a la placa: no hay electricidad
// ni tiempos de verdad, solo las decisiones del controlador.
//
//   tests/usb_hub/probar.sh        todo;  V=1 ensena los mensajes del controlador
#include "ext_port.c"
#include <stdbool.h>
#include <stdio.h>
enum { LOW, FULL, HIGH };
enum { N = 3 };
typedef struct {
    usb_port_status_t st;       // registros del concentrador
    int plug;                   // aparato: -1 nada
    int glitch;                 // reinicios que salen mal (rebote del interruptor)
    int cut;                    // reinicios cortados: se apaga y se enciende a mitad
    ext_port_hdl_t h;
    int want;                   // peticion en curso: 0 nada, 1 estado, 2 caracteristica
    int feature;
    bool set, recycle, usable, again, node;  // node: el aparato existe para el resto de la pila
    int rejected, reports;
} Port;
static Port port[N + 1];
static bool hubHigh, proc;
static const ext_port_driver_api_t *api;
static int fails, checks;
static void check(bool ok, const char *t) { ++checks; fails += !ok; printf("  %s %s\n", ok ? "ok   " : "FALLO", t); }
static int idx(ext_port_hdl_t h) { for (int i = 1; i <= N; i++) if (port[i].h == h) return i; return ((ext_port_t *)h)->constant.port_num; }
static void onProc(void *a) { (void)a; proc = true; }
static esp_err_t onRequest(ext_port_hdl_t h, ext_port_parent_request_data_t *d, void *a) {
    (void)a;
    if (d->type != EXT_PORT_PARENT_REQ_CONTROL) return ESP_OK;
    Port *p = &port[idx(h)];
    assert(!p->want);
    p->want = d->control.req == USB_B_REQUEST_HUB_GET_PORT_STATUS ? 1 : 2;
    p->feature = d->control.feature, p->set = d->control.req == USB_B_REQUEST_HUB_SET_PORT_FEATURE;
    return ESP_OK;
}
static void onEvent(ext_port_hdl_t h, ext_port_event_t e, void *a) {  // lo mismo que hace hub.c
    (void)a;
    Port *p = &port[idx(h)];
    usb_speed_t s;
    if (e == EXT_PORT_CONNECTED) {
        api->get_speed(h, &s);
        ++p->reports;
        if (hubHigh && s != USB_SPEED_HIGH) { ++p->rejected; api->disable(h); }
        else p->node = p->again = true;   // el enumerador pide un segundo reinicio
    } else if (e == EXT_PORT_RESET_COMPLETED) p->usable = true, p->again = false, api->active(h);
    else p->usable = p->again = false, p->recycle = p->node, p->node = false;  // solo se recicla lo que llego a existir
}
static void resetPort(Port *p) {
    p->st.wPortStatus.PORT_ENABLE = 0;
    if (p->plug < 0) return;
    const int s = p->plug == HIGH && !hubHigh ? FULL : p->plug;  // detras de un bus a 12, lo rapido va a 12
    p->st.wPortStatus.PORT_LOW_SPEED = s == LOW, p->st.wPortStatus.PORT_HIGH_SPEED = s == HIGH;
    if (p->cut > 0) { --p->cut; p->st.wPortChange.C_PORT_CONNECTION = 1; return; }
    if (p->glitch > 0) --p->glitch; else p->st.wPortStatus.PORT_ENABLE = 1;
    p->st.wPortChange.C_PORT_RESET = 1;
}
static void feature(Port *p) {
    if (p->set) {
        if (p->feature == USB_FEATURE_PORT_POWER) {
            p->st.wPortStatus.PORT_POWER = 1;
            if (p->plug >= 0) p->st.wPortStatus.PORT_CONNECTION = p->st.wPortChange.C_PORT_CONNECTION = 1;
        } else if (p->feature == USB_FEATURE_PORT_RESET) resetPort(p);
    } else if (p->feature == USB_FEATURE_PORT_ENABLE) p->st.wPortStatus.PORT_ENABLE = 0;
    else if (p->feature == USB_FEATURE_C_PORT_CONNECTION) p->st.wPortChange.C_PORT_CONNECTION = 0;
    else if (p->feature == USB_FEATURE_C_PORT_ENABLE) p->st.wPortChange.C_PORT_ENABLE = 0;
    else if (p->feature == USB_FEATURE_C_PORT_RESET) p->st.wPortChange.C_PORT_RESET = 0;
}
static void pump(int steps) {
    while (steps-- > 0) {
        if (proc) { proc = false; ext_port_process(); }
        for (int i = 1; i <= N; i++) {
            Port *p = &port[i];
            ext_port_t *x = (ext_port_t *)p->h;
            if (p->want) {
                const int w = p->want;
                p->want = 0;
                if (w == 1) api->set_status(p->h, &p->st);
                else { feature(p); api->req_process(p->h); }
            } else if (p->recycle) p->recycle = false, api->recycle(p->h);
            else if (p->again && x->state == USB_PORT_STATE_ENABLED && !x->action_flags) p->again = false, api->reset(p->h);
            else if (p->st.wPortChange.val && !x->flags.in_pending_list) api->get_status(p->h);  // aviso por interrupcion
        }
    }
}
static void plug(int i, int what) {  // enchufar, quitar o usar el interruptor
    Port *p = &port[i];
    p->plug = what;
    if (!p->st.wPortStatus.PORT_POWER) return;
    p->st.wPortStatus.PORT_CONNECTION = what >= 0, p->st.wPortStatus.PORT_ENABLE = 0;
    p->st.wPortChange.C_PORT_CONNECTION = 1;
}
static void begin(bool high, int a, int b, int c) {
    memset(port, 0, sizeof port);
    TAILQ_INIT(&p_ext_port_driver->single_thread.pending_tailq);  // concentrador nuevo: nada pendiente del anterior
    hubHigh = high, proc = false;
    const int d[N] = {a, b, c};
    for (int i = 1; i <= N; i++) {
        port[i].plug = d[i - 1];
        ext_port_config_t cfg = {&hubHigh, (uint8_t)i, 100};
        api->new(&cfg, (void **)&port[i].h);
    }
}
static bool all(bool a, bool b, bool c) { return port[1].usable == a && port[2].usable == b && port[3].usable == c; }
int main(void) {
    setvbuf(stdout, NULL, _IONBF, 0);
    ext_port_driver_config_t c = {onProc, NULL, onEvent, NULL, onRequest, NULL};
    ext_port_install(&c), api = ext_port_get_driver();
    puts("1. Modo directo (480): memoria, teclado y raton");
    begin(true, HIGH, FULL, LOW), pump(400);
    check(all(true, false, false), "la memoria va y los mandos se rechazan: el fallo que se veia");
    check(port[2].rejected == 1 && port[3].rejected == 1, "cada rechazo llega al juego una vez, sin bucles");
    begin(true, -1, FULL, -1), pump(400);
    check(all(false, false, false) && port[2].rejected == 1, "solo el teclado, sin memoria: tambien se rechaza");
    puts("2. Modo hub (12): los tres a la vez");
    begin(false, HIGH, FULL, LOW), pump(400);
    check(all(true, true, true), "memoria, teclado y raton utilizables");
    puts("3. Desenchufar y volver a enchufar, en todos los ordenes");
    static const int O[6][3] = {{1, 2, 3}, {1, 3, 2}, {2, 1, 3}, {2, 3, 1}, {3, 1, 2}, {3, 2, 1}}, D[N + 1] = {0, HIGH, FULL, LOW};
    bool good = true;
    for (int k = 0; k < 6; k++) {
        begin(false, -1, -1, -1), pump(200);
        for (int i = 0; i < N; i++) plug(O[k][i], D[O[k][i]]), pump(200);
        good &= all(true, true, true);
        for (int i = 0; i < N; i++) {
            plug(O[k][i], -1), pump(200);
            for (int j = 1; j <= N; j++) good &= port[j].usable == (j != O[k][i]);  // los otros dos ni se enteran
            plug(O[k][i], D[O[k][i]]), pump(200), good &= all(true, true, true);
        }
    }
    check(good, "6 ordenes de encendido; quitar uno no afecta a los demas y vuelve al ponerlo");
    puts("4. Interruptor que rebota");
    for (int g = 1; g <= 2; g++) {
        begin(false, HIGH, -1, -1), pump(200);
        port[2].glitch = g, plug(2, FULL), pump(400);
        check(all(true, true, false), g == 1 ? "falla un reinicio del puerto: se recupera solo" : "fallan dos seguidos: se recupera solo");
    }
    begin(false, HIGH, FULL, -1);
    for (int n = 0; n < 400 && !port[2].again; n++) pump(1);
    port[2].glitch = 1, pump(400);
    check(all(true, true, false), "falla el segundo reinicio, durante la enumeracion: se recupera solo");
    begin(false, HIGH, FULL, -1);
    for (int n = 0; n < 400 && !port[2].again; n++) pump(1);
    port[2].cut = 1, pump(400);
    check(all(true, true, false), "se apaga y enciende justo en ese reinicio: se recupera solo");
    unsigned r = 7;
    good = true;
    for (int k = 0; k < 20000; k++) {
        if (k % 200 == 0) begin(k & 1024, -1, -1, -1);
        r = r * 1103515245u + 12345u;
        const int i = 1 + (r >> 16) % N;
        if ((r >> 20) % 5 == 0) port[i].glitch = 1;
        if ((r >> 20) % 5 == 1) port[i].cut = 1;
        plug(i, (int)((r >> 24) % 4) - 1), pump((r >> 12) % 23);
        if (k % 200 == 199 && !hubHigh) {
            for (int j = 1; j <= N; j++) port[j].glitch = port[j].cut = 0, plug(j, -1);
            pump(300);
            for (int j = 1; j <= N; j++) plug(j, D[j]);
            pump(600);
            if (!all(true, true, true)) {
                good = false;
                for (int j = 1; j <= N; j++) {
                    const ext_port_t *x = (ext_port_t *)port[j].h;
                    if (!port[j].usable) printf("    vuelta %d puerto %d: estado %d aparato %d recicla %d pendiente %d candado %d intentos %d nodo %d pide %d reg %04x.%04x\n", k / 200, j, x->state, x->dev_state, x->flags.waiting_recycle, x->flags.in_pending_list, x->flags.status_lock, x->dev_reset_attempts, port[j].node, port[j].want, x->status.wPortStatus.val, x->status.wPortChange.val);
                }
            }
        }
    }
    check(good, "20 000 cambios al azar a destiempo: sin bloqueos ni asserts, y al final vuelven los tres");
    printf("%s %d comprobaciones, %d fallos\n", fails ? "FALLO:" : "ok:", checks, fails);
    return fails != 0;
}
