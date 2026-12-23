#pragma once
// La interfaz de SunPlay OS sobre LVGL. Todo ocurre en un solo hilo: el que llama a frame().
#include <map>
#include "os/system/system.h"
#include "os/ui/theme.h"
namespace sp::ui {
enum class Page : uint8_t { Home, Library, Store, Storage, Settings, None };
// Portadas e iconos ya preparados a su tamano, en PSRAM.
struct Art {
  lv_image_dsc_t cover{}, card{}, icon{};
  bool ready = false;
};
class Ui {
 public:
  explicit Ui(System& s) : sys(s) {}
  bool begin();                // false si no hay memoria
  void frame();                // una vuelta; se duerme lo que sobre
  // Para las pruebas y el simulador
  Page page() const { return page_; }
  lv_obj_t* focus() const { return focus_; }
  const char* focusText() const;
  bool focusOn(const char* text);
  int layers() const { return (int)layers_.size(); }
  bool booting() const { return boot_ != nullptr; }
  bool quickOpen() const { return quick_ != nullptr; }
  int cursorX() const { return px_; }
  int cursorY() const { return py_; }

  System& sys;

 private:
  // Navegacion
  void go(Page p);
  void rebuild();              // vuelve a montar la pagina, conservando lo elegido
  void setFocus(lv_obj_t* o, bool scroll = true);
  void moveFocus(int dx, int dy);
  void nextFocus(int step);
  std::vector<lv_obj_t*> controls() const;  // de la capa superior, en orden
  void onKey(const KeyPress& k);
  void onEvent(const Event& e);
  void pointer();
  lv_obj_t* scope() const { return layers_.back(); }
  // Capas sobre la pagina
  lv_obj_t* pushLayer(bool dim = true);
  void popLayer();
  lv_obj_t* dialog(int w, int h, const char* title);
  void ask(const char* title, const char* body, const char* yes, Fn f, bool danger = false);
  void inform(const char* title, const std::string& body);
  void prompt(const char* title, const char* value, bool secret, int max, std::function<void(const char*)> f);
  void choose(const char* title, const std::vector<std::string>& options, int now, std::function<void(int)> f);
  void toast(int level, const std::string& t);
  // Paginas
  void header();
  void updateHeader();
  void home(lv_obj_t* b), library(lv_obj_t* b), store(lv_obj_t* b), storage(lv_obj_t* b), settings(lv_obj_t* b);
  void gameOptions(const Game& g);
  void destination(const char* title, uint64_t need, const std::function<DestinationCheck(int)>& check, std::function<void(int)> f);
  void installFlow();          // elegir paquete
  void installPackage(const Package& p);
  void jobDialog();
  void savesPage(lv_obj_t* b), monitorPage(lv_obj_t* b), noticesPage(lv_obj_t* b), wifiPage(lv_obj_t* b), filesPage(lv_obj_t* b);
  void displayPage(lv_obj_t* b), soundPage(lv_obj_t* b), inputPage(lv_obj_t* b), timePage(lv_obj_t* b), profilesPage(lv_obj_t* b), gamesPage(lv_obj_t* b), updatePage(lv_obj_t* b), systemPage(lv_obj_t* b), powerPage(lv_obj_t* b);
  void stepper(lv_obj_t* p, int y, const char* title, std::function<std::string()> value, std::function<void(int)> change);
  void toggle(lv_obj_t* p, int y, const char* title, bool on, std::function<void(bool)> change);
  void diagnosis();
  void fileMenu(int slot, const std::string& path, const Entry& e);
  void sub(const char* title, void (Ui::*f)(lv_obj_t*));  // subpagina de Ajustes o Almacenamiento
  void startGame(const Game& g);
  void leaveGame();
  void quickMenu();
  void quickPage();
  void driveLostPage();
  void quitGame();
  void saveGame(Fn then);
  void bootScreen();
  void endBoot();
  // Arte
  Art* art(const Game& g);
  Art* artOf(int slot, const std::string& key, const std::string& cover, const std::string& icon, const std::string& pkg);
  lv_obj_t* picture(lv_obj_t* p, int x, int y, int w, int h, const lv_image_dsc_t* i, int radius);
  lv_obj_t* gameCard(lv_obj_t* p, int x, int y, int w, int h, const Game& g, Fn f);
  // Pantalla
  static void flush(lv_display_t* d, const lv_area_t* a, uint8_t* px);
  void drawBuffers(bool arena);

  lv_display_t* disp_ = nullptr;
  uint16_t* canvas_ = nullptr;
  uint8_t* small_ = nullptr;   // tampon de dibujo cuando la arena es del juego
  uint16_t* backdrop_ = nullptr;
  lv_image_dsc_t backImg_{};
  lv_indev_t* mouse_ = nullptr;
  bool dirty_ = false;
  lv_obj_t *root_ = nullptr, *back_ = nullptr, *head_ = nullptr, *body_ = nullptr, *cursor_ = nullptr, *toasts_ = nullptr;
  lv_obj_t *boot_ = nullptr, *quick_ = nullptr, *focus_ = nullptr, *field_ = nullptr;
  lv_obj_t *wifiIcon_ = nullptr, *kbIcon_ = nullptr, *msIcon_ = nullptr, *usbIcon_ = nullptr, *clock_ = nullptr, *jobChip_ = nullptr, *battery_ = nullptr;
  std::vector<lv_obj_t*> layers_;
  std::vector<lv_obj_t*> focusStack_;
  Page page_ = Page::None;
  void (Ui::*sub_)(lv_obj_t*) = nullptr;
  Str<48> subTitle_;
  Fn live_;                    // refresco de la capa superior, 4 veces por segundo
  std::vector<Fn> liveStack_;
  uint64_t liveAt_ = 0, bootAt_ = 0, toastAt_ = 0, repeatAt_ = 0, cursorAt_ = 0, warned_ = 0;
  KeyPress repeat_{};
  bool pressed_ = false, right_ = false, inGame_ = false, lost_ = false, wantRestart_ = false, bootDone_ = false;
  int px_ = 400, py_ = 240;
  Str<41> chosen_;             // juego elegido en la biblioteca
  std::vector<WifiNet> nets_;
  bool scanning_ = false;
  std::map<std::string, Art*> art_;
  std::string dir_;            // explorador de archivos
  int dirSlot_ = 0;
};
}  // namespace sp::ui
