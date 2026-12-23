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
LIBS = {
    "lvgl": ("https://codeload.github.com/lvgl/lvgl/tar.gz/refs/tags/v9.3.0", ("src/", "lvgl.h", "lvgl_private.h", "lv_version.h", "LICENCE.txt"),
             "dd4788654cc6cadaf224a6f54de09c8ad60f63a2c46fac2824c6f5779d48acab"),
    "esp_hosted": ("https://codeload.github.com/espressif/esp-hosted-mcu/tar.gz/refs/tags/v2.13.1", ("host/", "common/", "CMakeLists.txt", "Kconfig", "LICENSE", "idf_component.yml", "sdkconfig.rename"),
                   "208efa2fc57539ac8988db56d5963a612c6e5941219b73067588c532b7e6b42d"),
    "esp_wifi_remote": ("https://codeload.github.com/espressif/esp-wifi-remote/tar.gz/896c12ed915adcb2f9a8297fe65814af6d1b7bf6", ("components/esp_wifi_remote/",),
                        "d983c67a8b62432d2baa2a923799b822c04f66b681b2d56e27ef8cf24f2d8b7e"),
    # Va dentro de ESP-Hosted, que lo trae como submodulo
    "esp_hosted/common/protobuf-c": ("https://codeload.github.com/protobuf-c/protobuf-c/tar.gz/refs/tags/v1.4.1", ("protobuf-c/protobuf-c.c", "protobuf-c/protobuf-c.h", "LICENSE"),
                                     "b523783915edff01572b4b1459c053a5b5ecf2999d67ed94c4c205f2f103b937"),
}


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
        data = urllib.request.urlopen(url, timeout=120).read()
        tmp = T / (name.replace("/", "_") + ".tmp")
        shutil.rmtree(tmp, ignore_errors=True)
        with tarfile.open(fileobj=io.BytesIO(data)) as t:
            for m in t:
                p = m.name.split("/", 1)[1] if "/" in m.name else ""
                k = next((k for k in keep if p.startswith(k)), None)
                if not m.isfile() or not k or ".." in p.split("/"):
                    continue
                if len(keep) == 1:
                    p = p[len(k):]
                o = tmp / p
                o.parent.mkdir(parents=True, exist_ok=True)
                o.write_bytes(t.extractfile(m).read())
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


main()
