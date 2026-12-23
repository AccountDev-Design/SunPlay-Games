#!/usr/bin/env python3
"""Descarga las bibliotecas de terceros en sunplay/third_party/, en versiones fijas. Solo Python 3.8+.

    python sunplay/tools/dependencias.py              descarga lo que falte
    python sunplay/tools/dependencias.py --comprobar  revisa lo que hay, sin red

Se comprueba el contenido (SHA-256 de todos los archivos que se usan), no el .tar.gz: GitHub puede
volver a comprimirlo. Si no coincide, no se instala nada."""
import hashlib
import io
import pathlib
import shutil
import sys
import tarfile
import urllib.request

T = pathlib.Path(__file__).resolve().parent.parent / "third_party"
C6 = ("slave/", "common/", "tools/", "sdkconfig.rename")   # solo para compilar el firmware del ESP32-C6 (modulo_c6.sh)
LIBS = {
    "lvgl": ("https://codeload.github.com/lvgl/lvgl/tar.gz/refs/tags/v9.3.0", ("src/", "lvgl.h", "lvgl_private.h", "lv_version.h", "LICENCE.txt"),
             "e7d8d9e65dc93cdcc8d24aa059610ea83db67b4754945c6b6ffc78d3a1bb5a57"),
    "esp_hosted": ("https://codeload.github.com/espressif/esp-hosted-mcu/tar.gz/refs/tags/v2.13.1", ("host/", "common/", "CMakeLists.txt", "Kconfig", "LICENSE", "idf_component.yml", "sdkconfig.rename"),
                   "4c2b6d31502fd2264b095b8a5d7a436ed325f99749b23424cb56a2fb201aa095"),
    "esp_wifi_remote": ("https://codeload.github.com/espressif/esp-wifi-remote/tar.gz/896c12ed915adcb2f9a8297fe65814af6d1b7bf6", ("components/esp_wifi_remote/",),
                        "d983c67a8b62432d2baa2a923799b822c04f66b681b2d56e27ef8cf24f2d8b7e"),
    # Va dentro de ESP-Hosted, que lo trae como submodulo
    "esp_hosted/common/protobuf-c": ("https://codeload.github.com/protobuf-c/protobuf-c/tar.gz/refs/tags/v1.4.1", ("protobuf-c/protobuf-c.c", "protobuf-c/protobuf-c.h", "LICENSE"),
                                     "b523783915edff01572b4b1459c053a5b5ecf2999d67ed94c4c205f2f103b937"),
}

# Correcciones propias: (archivo, texto, texto nuevo, veces). La suma de LIBS es la del contenido ya corregido.
SDIO = "host/port/esp/freertos/src/port_esp_hosted_host_sdio.c"
FIXES = {
    # Las esquinas de una sombra leian hasta una fila mas alla del final del buffer
    "lvgl": [("src/draw/sw/lv_draw_sw_box_shadow.c", "lv_memcpy(mask_buf, sh_buf_tmp, corner_size);", "lv_memcpy(mask_buf, sh_buf_tmp, w);", 4)],
    # Un ESP32-C6 que contesta a medias tumbaba la consola: se devuelve el error, que ya se sabe tratar.
    # Tras un primer fallo, los reintentos quedaban agotados hasta reiniciar.
    "esp_hosted": [(SDIO, "ESP_ERROR_CHECK(", "HOSTED_TRY(", 10),
                   (SDIO, "DEFINE_LOG_TAG(", "#define HOSTED_TRY(x) do { esp_err_t err_ = (x); if (err_ != ESP_OK) return err_; } while (0)\n\nDEFINE_LOG_TAG(", 1),
                   ("host/drivers/transport/transport_drv.c", "slave transport up\");\n", "slave transport up\");\n\t\t\t\tretry_slave_connection = 0;\n", 1)],
}


def fix(name, root):
    for f, old, new, n in FIXES.get(name, []):
        t = (root / f).read_text("utf-8")
        if t.count(old) != n:
            sys.exit(f"{name}: {f} no es como se esperaba")
        (root / f).write_bytes(t.replace(old, new).encode("utf-8"))


def fetch(url, keep, tmp):
    shutil.rmtree(tmp, ignore_errors=True)
    data = urllib.request.urlopen(url, timeout=120).read()
    with tarfile.open(fileobj=io.BytesIO(data)) as t:
        for m in t:
            p = m.name.split("/", 1)[1] if "/" in m.name else ""
            k = next((k for k in keep if p.startswith(k)), None)
            if not m.isfile() or not k or ".." in p.split("/"):
                continue
            o = tmp / (p[len(k):] if len(keep) == 1 else p)
            o.parent.mkdir(parents=True, exist_ok=True)
            o.write_bytes(t.extractfile(m).read())


def digest(root):
    h = hashlib.sha256()
    for p in sorted(root.rglob("*"), key=lambda p: p.relative_to(root).as_posix()):
        if p.is_file() and "common/protobuf-c" not in p.relative_to(root).as_posix():
            h.update(p.relative_to(root).as_posix().encode() + b"\0" + hashlib.sha256(p.read_bytes()).digest())
    return h.hexdigest()


def main():
    only_check, ok = "--comprobar" in sys.argv, True
    for name, (url, keep, want) in LIBS.items():
        d = T / name
        if d.is_dir() and digest(d) == want:
            print(f"{name}: correcto")
            continue
        if only_check:
            print(f"{name}: falta o no coincide")
            ok = False
            continue
        print(f"{name}: descargando {url}", flush=True)
        tmp = T / (name.replace("/", "_") + ".tmp")
        fetch(url, keep, tmp)
        fix(name, tmp)
        got = digest(tmp)
        if got != want:
            print(f"{name}: el contenido no es el esperado\n  esperado {want}\n  recibido {got}")
            ok = False
            continue
        shutil.rmtree(d, ignore_errors=True)
        d.parent.mkdir(parents=True, exist_ok=True)
        tmp.rename(d)
        print(f"{name}: correcto")
    sys.exit(not ok)


if __name__ == "__main__":
    main()
