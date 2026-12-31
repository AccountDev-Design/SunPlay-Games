#pragma once
// Todo lo que se dice en el juego pasa por aqui: historia, vecinos, conductores, dependientes, policias y radio. Cada intervencion une la
// grabacion, la boca de quien habla y su subtitulo, que empiezan y se cortan a la vez.
//
//   canal         a quien va dirigido. Solo se escribe en pantalla lo que se le dice al jugador en un trato que ha empezado el, o en la historia.
//                 Lo que hablan los vecinos entre ellos, lo que se dicen los policias y lo que se grita en la calle se oye si se esta cerca, y
//                 nunca se transcribe
//   preferencia   lo importante calla a lo que lo es menos; nunca al reves. Durante la historia, la calle baja la voz
//   subtitulo     sale cuando empieza a oirse, dura lo que la frase y al menos lo que se tarda en leerla; las largas, por partes. Hay dos
//                 renglones: otra voz no quita el que se esta leyendo salvo que importe mas
//   charlas       quienes estan juntos conversan por turnos, con un tema segun lo que sean uno para otro, el sitio y la hora
//   sin sonido    si no hay grabacion, el subtitulo sale igual
#include "game/audio/audio.h"
#include "game/npc/folk.h"
namespace gp4 {
class Session;
class Art;
struct Emisor {                                  // quien habla
  enum K : uint8_t { Nadie, Peaton, Multitud, Sala, Coche, Copiloto, Heroe, Lejos, Emisora, EmisoraCoche, Aire } k = Nadie;   // Lejos: por telefono, solo en la historia; Emisora: la central, por el aparato de un agente o de una patrulla; Aire: el altavoz o la radio de un helicoptero
  int16_t id = -1, folk = -1;
  uint32_t uid = 0;                              // peaton: para no confundirlo con otro que ocupe su hueco
  int8_t perfil = 0;
  float tono = 1;                                // cada persona, algo mas grave o mas aguda
};
enum class Prio : uint8_t { Charla, Calle, Trato, Suceso, Policia, Heroe, Historia, Cine };
// A quien va dirigida cada frase. Decide si se escribe; que se oiga o no depende solo de la distancia
enum class Canal : uint8_t {
  Vecinos,    // privado: conversaciones de los ciudadanos entre ellos
  Policial,   // privado: agentes, patrullas y central
  Calle,      // en voz alta, para cualquiera: gritos, avisos, ordenes a distancia, protestas. Se percibe oyendolo
  Jugador,    // al jugador, en una conversacion o en un trato que tiene con esa persona: se escribe
  Historia,   // misiones y cinematicas: se escribe
  Count
};
constexpr bool seEscribe(Canal c) { return c >= Canal::Jugador; }
class Dialogo {
 public:
  void begin(Session* s) { s_ = s; }
  void oido(Audio* a) { a_ = a; }
  Bancos bancos;
  // ---- Quien ----
  Emisor peaton(int i) const;
  Emisor multitud(int i) const;
  Emisor conductor(int car) const;
  Emisor copiloto(int car) const;
  Emisor sala(int i) const;
  Emisor actor(int ped) const;                   // peaton de una escena
  Emisor radio(int perfil) const { Emisor e; e.k = Emisor::Lejos, e.perfil = (int8_t)perfil; return e; }
  Emisor central() const;                        // la central, por el aparato del agente o la patrulla mas cercanos; Nadie si no hay ninguno al lado
  Emisor aire(int h) const;                      // un helicoptero; Nadie si no esta
  Emisor heroe() const { Emisor e; e.k = Emisor::Heroe; return e; }
  int vozMateo() const;                          // su voz de ahora: nino, adolescente o adulto
  // ---- Decir algo ----
  // Una frase del guion para esa situacion. `delay`: segundos hasta empezar. false: no hay sitio o ya habla de algo mas importante
  bool dice(uint32_t caso, const Emisor& e, Canal k, Prio p, float delay = 0, const char* who = nullptr);
  // Una frase concreta de la historia, con su voz de voces.bin
  bool fija(const char* text, const char* who, int voice, const Emisor& e, Prio p, bool close, bool radio);
  void calla(Prio hasta);                        // corta lo que tenga esa preferencia o menos
  void solo(Prio p);                             // corta lo de esa preferencia, y nada mas
  bool habla(const Emisor& e) const;
  bool golpe = false;                            // el siguiente suceso es un choque o un atropello
  void suceso(V3 at, float radius);              // algo grave: gritos, y luego comentarios
  Emisor cercano(V3 at, float r, int menos = -1) const;   // un vecino cerca de un punto
  bool hablando(Prio desde) const;               // alguien esta diciendo algo de esa preferencia o mas
  void update(float dt, bool calle);             // calle: la ciudad esta viva (no hay menu, escena ni mision hablando)
  // ---- Subtitulos ----
  void draw(Art& art, bool big, bool back, bool film) const;
  struct Rotulo {                                // un renglon
    char text[232] = "";
    const char* who = nullptr;
    Prio prio = Prio::Charla;
    bool on = false, radio = false, oye = false, cortado = false;   // oye: aun suena; cortado: a quien hablaba lo han interrumpido
    float t = 0, dura = 0;                       // desde que salio; cuanto estara
    int8_t habla = -1;                           // la intervencion a la que pertenece
    uint8_t n = 0;                               // partes
    uint8_t cut[6] = {}, tinta = 0;
    int parte() const;
  } rotulo[2];
  bool grande = false;                           // letra grande: partes mas cortas
  float ultima = 0;                              // lo que dura lo ultimo que se ha dicho
  int sinVoz = 0;                                // frases de la historia sin grabacion (deberia ser 0) y la ultima
  const char* sinVozTexto = nullptr;
  static float leer(const char* text);           // segundos que se tarda en leerlo
  // ---- Conversacion con el jugador ----
  void conversa(const Emisor& con) { con_ = con, conT_ = 0; }   // la empieza el jugador al hablarle. Acaba al alejarse o cuando ya no se dice nada
  bool conversando() const { return con_.k != Emisor::Nadie; }
  struct Stats {
    int dichas = 0, charlas = 0, turnos = 0, rotulos = 0, cortados = 0, simultaneas = 0, sinSitio = 0, silencios = 0;   // silencios: cambio de escena, detencion...
    float menos = 1e9f;                          // lo que menos ha durado un subtitulo que nadie ha interrumpido
    int casos = 0;
    int canal[(int)Canal::Count] = {}, escritas[(int)Canal::Count] = {};   // frases oidas y frases escritas por canal: de los tres primeros, ninguna escrita
  } stats;
  static constexpr int kHablas = 6;

 private:
  struct Habla {
    bool on = false, espera = false, suena = false, sub = false;
    Emisor e;
    char text[232] = "";
    const char* who = nullptr;
    Pista p;
    Canal canal = Canal::Vecinos;
    Prio prio = Prio::Charla;
    float t = 0, total = 0, tono = 1, range = 30, gain = 1;
    bool close = false, radio = false;
    int voz = -1;
  } h_[kHablas];
  struct Pendiente { uint32_t caso = 0; Emisor e; Canal k = Canal::Calle; Prio p = Prio::Charla; float t = 0; const char* who = nullptr; } cola_[16];
  struct Charla { bool on = false; Emisor a, b; int banco = 0, dlg = 0, turno = 0, habla = -1; float gap = 0, t = 0; } charla_[2];
  struct Hecho { int16_t folk = -1; float t = 0; } hecho_[24];   // quien ha hablado hace poco
  int nueva(const Emisor& e, Prio p);            // hueco para una intervencion, o -1
  int empieza(const Bancos::Toma& t, const Emisor& e, Canal k, Prio p, const char* who);
  bool resuelve(Emisor& e, V3& at);              // donde esta ahora; si ha cambiado de nivel, lo sigue. false: ya no esta
  void rotula(int h);
  void corta(int h);
  void charlas(float dt);
  void murmullos(float dt);                      // lo que dice cada uno por su cuenta: el telefono, un escaparate, la lluvia
  void bocinas(float dt);
  void agentes(float dt);                        // los policias entre ellos, con la gente y con la central
  bool reciente(int folk) const;
  void anota(int folk, float t);
  void gesto(const Emisor& e, float t);
  Trato trato(int a, int b) const;
  Lugar lugar(V3 p) const;
  void conversacion(float dt);
  Emisor con_;                                   // con quien habla el jugador
  float conT_ = 0;                               // segundos desde lo ultimo que se dijeron
  Session* s_ = nullptr;
  Audio* a_ = nullptr;
  Rng rng_{77};
  float time_ = 0, buscaT_ = 1, murmuraT_ = 2, agenteT_ = 3, radioT_ = 6;
  float bocinaT_ = 1, sucesoT_ = -9;
  int fase_ = 0;
};
}  // namespace gp4
