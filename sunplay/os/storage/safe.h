#pragma once
// SunPlay Safe Storage: escrituras que aguantan un corte en cualquier instante.
#include <functional>
#include "os/storage/volumes.h"
namespace sp {
// Archivo pequeno con cabecera (numero de orden y suma). Se escribe en .tmp, se relee y se cambia de
// nombre; la version anterior queda en .bak. Al leer gana la mas nueva que este sana.
bool safeWrite(Volume& v, const std::string& path, const void* p, uint32_t n);
bool safeRead(Volume& v, const std::string& path, std::string& out, bool* recovered = nullptr);
void safeRemove(Volume& v, const std::string& path);

// Borra una carpeta entera. Solo admite rutas dentro de SunPlay/ salvo que `any` sea true.
bool removeTree(Volume& v, const std::string& path, bool any = false);
uint64_t treeSize(Volume& v, const std::string& path);
// Copia con comprobacion: vuelve a leer el destino y compara su SHA-256. progress devuelve false para cancelar.
using Progress = std::function<bool(uint64_t)>;
bool copyFile(Volume& a, const std::string& from, Volume& b, const std::string& to, const Progress& progress = {});
bool copyTree(Volume& a, const std::string& from, Volume& b, const std::string& to, const Progress& progress = {});
bool hashFile(Volume& v, const std::string& path, uint8_t out[32], const Progress& progress = {});
}  // namespace sp
