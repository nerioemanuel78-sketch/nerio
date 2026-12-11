#include <Geode/Geode.hpp>
#include <map>
#include <set>
#include <Geode/ui/OverlayManager.hpp>
#include <Geode/ui/Notification.hpp>
#include <algorithm>
#include <cmath>
#include <set>
#include <vector>

using namespace geode::prelude;

static void aviso(std::string const& texto) {
    Notification::create(texto)->show();
}

using Celda = std::pair<int, int>;

static Celda casilla(CCPoint p) {
    return { static_cast<int>(std::floor(p.x / 30.f)), static_cast<int>(std::floor(p.y / 30.f)) };
}

// numero repetible por casilla: asi aplicar dos veces da el mismo resultado
static unsigned azar(Celda c, unsigned sal) {
    unsigned h = static_cast<unsigned>(c.first) * 73856093u ^ static_cast<unsigned>(c.second) * 19349663u ^ sal * 83492791u;
    h ^= h >> 13; h *= 0x5bd1e995u; h ^= h >> 15;
    return h;
}

// ---------- ESTILOS ----------
struct Estilo {
    char const* nombre;
    ccColor3B linea, brillo, relleno, tenue, fondo, suelo;
    unsigned cadenaCada = 4;  // 1 de cada N bloques con borde de abajo cuelga una cadena
    unsigned luzCada = 5;     // 1 de cada N bloques con borde de arriba lleva una luz
    bool cristales = false;   // flecos de cristal en techo y suelo (como el nivel de ejemplo)
};

static Estilo const ESTILOS[8] = {
    { "Blanco glow",  {255, 255, 255}, {255, 255, 255}, {5, 5, 8},    {55, 55, 65},   {0, 0, 0},    {0, 0, 0} },
    { "Azul tech",    {110, 200, 255}, {0, 150, 255},   {6, 14, 40},  {20, 70, 130},  {18, 55, 150}, {5, 15, 55} },
    { "Rojo infierno",{255, 80, 70},   {255, 20, 20},   {14, 2, 4},   {90, 18, 24},   {22, 0, 0},   {10, 0, 0} },
    { "Morado neon",  {205, 130, 255}, {160, 40, 255},  {10, 4, 24},  {75, 32, 120},  {18, 4, 42},  {8, 2, 20} },
    // verdes oscuros, luz calida como de atardecer, muchas lianas (cadenas) y luciernagas (luces)
    { "Jardin magico",{120, 225, 160}, {255, 215, 110}, {4, 14, 11},  {28, 80, 62},   {8, 32, 24},   {3, 14, 10}, 2, 3 },
    // piedra gris azulada con lianas y una luz calida suave
    { "Ruinas",       {150, 175, 140}, {230, 215, 150}, {26, 30, 30}, {52, 62, 58},   {80, 105, 100}, {38, 44, 42}, 2, 4 },
    // gris oscuro y blanco apagado, casi sin adornos que cuelguen
    { "Gotico",       {205, 210, 215}, {150, 160, 175}, {14, 14, 16}, {44, 44, 50},   {14, 14, 15},  {5, 5, 6},    7, 6 },
    // sacado de tu nivel: fondo y suelo negros, azul (40,125,255), cristales y destellos en los bordes
    { "Cristal azul", {90, 170, 255},  {40, 125, 255},  {3, 0, 37},   {20, 30, 110},  {0, 0, 0},      {0, 0, 0},    5, 4, true },
};

struct Ajustes {
    int estilo = 0;
    bool glow = true;
    bool engranajes = true;
    bool cadenas = true;
    bool todoElNivel = false;
    int acento = 0;   // 0 = el del estilo
};
static Ajustes s_aj;

struct Acento { char const* nombre; ccColor3B color; };
static Acento const ACENTOS[6] = {
    { "del estilo", {255, 255, 255} }, { "Cian", {60, 230, 255} }, { "Rojo", {255, 50, 50} },
    { "Verde", {70, 255, 120} }, { "Dorado", {255, 200, 60} }, { "Rosa", {255, 90, 200} },
};

// canales de color propios de Nerio
constexpr int C_LINEA = 920, C_BRILLO = 921, C_RELLENO = 922, C_TENUE = 923;

// para poder deshacer
static LevelEditorLayer* s_editor = nullptr;
static std::vector<Ref<GameObject>> s_creados;
static std::vector<std::pair<Ref<GameObject>, int>> s_recoloreados;

static void deshacer(bool avisar) {
    auto editor = LevelEditorLayer::get();
    if (editor && editor == s_editor) {
        for (auto& obj : s_creados) editor->removeObject(obj, true);
        for (auto& [obj, canal] : s_recoloreados) {
            if (obj->m_baseColor) obj->m_baseColor->m_colorID = canal;
        }
    }
    bool habia = !s_creados.empty();
    s_creados.clear();
    s_recoloreados.clear();
    if (avisar) aviso(habia ? "Deco deshecha" : "No hay nada que deshacer");
}

static void autoDeco() {
    auto editor = LevelEditorLayer::get();
    if (!editor || !editor->m_editorUI || !editor->m_effectManager) return;

    if (s_editor != editor) {
        s_creados.clear();
        s_recoloreados.clear();
        s_editor = editor;
    }
    // volver a aplicar reemplaza la deco anterior en vez de apilarla
    deshacer(false);

    auto const& E = ESTILOS[s_aj.estilo];

    // todos los solidos del nivel: sirven para saber que lados quedan expuestos
    std::set<Celda> solidos;
    for (auto obj : CCArrayExt<GameObject*>(editor->m_objects)) {
        if (obj->m_objectType == GameObjectType::Solid) solidos.insert(casilla(obj->getPosition()));
    }

    std::vector<GameObject*> bloques, pinchos;
    auto reparto = [&](GameObject* obj) {
        if (obj->m_objectType == GameObjectType::Solid) bloques.push_back(obj);
        else if (obj->m_objectType == GameObjectType::Hazard) pinchos.push_back(obj);
    };
    if (s_aj.todoElNivel) {
        for (auto obj : CCArrayExt<GameObject*>(editor->m_objects)) reparto(obj);
    } else {
        auto seleccion = editor->m_editorUI->getSelectedObjects();
        if (seleccion) {
            for (auto obj : CCArrayExt<GameObject*>(seleccion)) reparto(obj);
        }
    }
    if (bloques.empty() && pinchos.empty()) {
        aviso("Selecciona bloques o pinchos primero");
        return;
    }

    // acento elegido por el usuario (como "Customize" del video)
    ccColor3B linea = E.linea, brillo = E.brillo;
    if (s_aj.acento > 0) { linea = ACENTOS[s_aj.acento].color; brillo = ACENTOS[s_aj.acento].color; }

    // los canales nuevos no existen hasta que algo los usa, asi que ademas de la accion
    // se pone un trigger de color real (ID 899) justo antes del inicio del nivel
    int filaTrigger = 0;
    auto color = [&](int canal, ccColor3B c, bool blending) {
        // colores base del nivel (los que muestra el editor) y los de ejecucion
        auto poner = [&](GJEffectManager* manager) {
            if (!manager) return;
            if (auto accion = manager->getColorAction(canal)) {
                accion->m_color = c;
                accion->m_fromColor = c;
                accion->m_blending = blending;
            }
        };
        if (editor->m_levelSettings) poner(editor->m_levelSettings->m_effectManager);
        poner(editor->m_effectManager);
        if (canal >= 900 && canal < 1000) {
            if (auto obj = editor->createObject(899, ccp(-60.f, 15.f + 30.f * filaTrigger++), false)) {
                if (auto t = typeinfo_cast<EffectGameObject*>(obj)) {
                    t->m_targetGroupID = canal;
                    t->m_triggerTargetColor = c;
                    t->m_duration = 0.f;
                    t->m_usesBlending = blending;
                    t->m_opacity = 1.f;
                }
                s_creados.push_back(obj);
            }
        }
    };
    color(C_LINEA, linea, false);
    color(C_BRILLO, brillo, true);
    color(C_RELLENO, E.relleno, false);
    color(C_TENUE, E.tenue, false);
    color(1000, E.fondo, false);   // fondo del nivel
    color(1001, E.suelo, false);   // suelo
    color(1002, linea, false);     // linea del suelo

    int puestos = 0;
    auto crear = [&](int id, CCPoint pos, float giro, int canal, ZLayer capa, float escala = 1.f) {
        auto obj = editor->createObject(id, pos, false);
        if (!obj) return;
        obj->setRotation(giro);
        if (escala != 1.f) obj->setScale(escala);
        obj->m_isNoTouch = true;                       // solo decoracion, no choca
        if (obj->m_baseColor) obj->m_baseColor->m_colorID = canal;
        obj->m_zLayer = capa;
        s_creados.push_back(obj);
        puestos++;
    };
    auto recolorear = [&](GameObject* obj, int canal) {
        if (!obj->m_baseColor) return;
        s_recoloreados.push_back({ obj, obj->m_baseColor->m_colorID });
        obj->m_baseColor->m_colorID = canal;
    };

    // arriba, derecha, abajo, izquierda
    int const dx[4] = { 0, 1, 0, -1 };
    int const dy[4] = { 1, 0, -1, 0 };
    constexpr float D = 25.f;   // separacion del brillo

    std::vector<Celda> engranajesPuestos;
    std::set<Celda> cadenasPuestas;
    auto solido = [&](int x, int y) { return solidos.count({ x, y }) > 0; };

    for (auto bloque : bloques) {
        auto pos = bloque->getPosition();
        auto c = casilla(pos);
        recolorear(bloque, C_RELLENO);

        bool libre[4];
        for (int i = 0; i < 4; i++) libre[i] = !solidos.count({ c.first + dx[i], c.second + dy[i] });
        bool interior = !(libre[0] || libre[1] || libre[2] || libre[3]);

        // 1) linea fina brillante solo en los lados expuestos
        for (int i = 0; i < 4; i++) {
            if (!libre[i]) continue;
            crear(468, ccp(pos.x + dx[i] * 14.f, pos.y + dy[i] * 14.f), (i % 2) * 90.f, C_LINEA, ZLayer::T1);
        }

        // 2) brillo suave hacia afuera, con esquinas donde dos lados expuestos se juntan
        if (s_aj.glow) {
            for (int i = 0; i < 4; i++) {
                if (libre[i]) crear(503, ccp(pos.x + dx[i] * D, pos.y + dy[i] * D), i * 90.f, C_BRILLO, ZLayer::B2);
                int j = (i + 1) % 4;
                if (libre[i] && libre[j]) {
                    crear(504, ccp(pos.x + (dx[i] + dx[j]) * D, pos.y + (dy[i] + dy[j]) * D),
                          ((i + 1) % 4) * 90.f, C_BRILLO, ZLayer::B2);
                }
            }
        }

        // 3) interior: marco tenue para que no sea un cuadro negro liso
        if (interior) {
            crear(69, pos, 0.f, C_TENUE, ZLayer::B3);
            // engranaje: pocos, siempre dentro de una masa de bloques de 3x3 y bien separados
            if (s_aj.engranajes && azar(c, 1) % 10 == 0) {
                bool cabe = true;
                for (int ax = -1; ax <= 1 && cabe; ax++)
                    for (int ay = -1; ay <= 1; ay++)
                        if (!solido(c.first + ax, c.second + ay)) { cabe = false; break; }
                for (auto const& g : engranajesPuestos) {
                    if (std::max(std::abs(g.first - c.first), std::abs(g.second - c.second)) < 6) cabe = false;
                }
                if (cabe) {
                    engranajesPuestos.push_back(c);
                    crear(1886, pos, 0.f, C_BRILLO, ZLayer::B2);
                    crear(86, pos, 0.f, C_LINEA, ZLayer::T1);
                }
            }
        }

        // 4) cadenas que cuelgan del borde de abajo, sin pasar el suelo y sin pegarse entre si
        if (s_aj.cadenas && libre[2] && pos.y - 30.f >= 44.f && azar(c, 2) % E.cadenaCada == 0
            && !cadenasPuestas.count({ c.first - 1, c.second }) && !cadenasPuestas.count({ c.first + 1, c.second })) {
            cadenasPuestas.insert(c);
            crear(41, ccp(pos.x, pos.y - 30.f), 0.f, C_LINEA, ZLayer::B1);
        }

        // 5) luz pequena sobre el borde de arriba
        if (s_aj.glow && libre[0] && azar(c, 3) % E.luzCada == 0) {
            crear(1887, ccp(pos.x, pos.y + 15.f), 0.f, C_BRILLO, ZLayer::B2);
        }

        // 6) estilo cristal (leido de tu nivel): la "roca" oscura (ID 1647) se apila encimada y girada
        //    al azar a lo largo de TODOS los bordes expuestos; los destellos (1853) van pegados al
        //    borde y un resplandor suave azul queda detras
        if (E.cristales) {
            for (int i = 0; i < 4; i++) {
                if (!libre[i]) continue;
                if (i == 2 && pos.y - 30.f < 44.f) continue;   // nada bajo el suelo
                if (azar(c, 10 + i) % 3 == 0) continue;        // deja huecos para que respire
                float giro = float(azar(c, 20 + i) % 360);
                crear(1647, ccp(pos.x + dx[i] * 16.f, pos.y + dy[i] * 16.f), giro, C_TENUE, ZLayer::B2, 1.5f);
            }
            for (int i = 0; i < 4; i++) {
                if (libre[i] && azar(c, 30 + i) % 3 != 2)
                    crear(1853, ccp(pos.x + dx[i] * 14.f + float(int(azar(c, 8) % 12) - 6) * (i % 2 == 0),
                                    pos.y + dy[i] * 14.f + float(int(azar(c, 9) % 12) - 6) * (i % 2 == 1)),
                          float(azar(c, 40 + i) % 360), C_LINEA, ZLayer::B3, 0.5f);   // detras de la roca, se ve por los huecos
            }
            if (libre[0] && azar(c, 7) % 5 == 0)
                crear(1472, ccp(pos.x, pos.y + 30.f), 0.f, C_BRILLO, ZLayer::B3, 1.4f);
        }
    }

    // pinchos: mismo color de linea y resplandor detras
    for (auto pincho : pinchos) {
        recolorear(pincho, C_LINEA);
        if (s_aj.glow) crear(1886, pincho->getPosition(), 0.f, C_BRILLO, ZLayer::B2);
    }

    aviso(fmt::format("{}: {} piezas", E.nombre, puestos));
}

static void cambiarFondo(int numero) {
    auto editor = LevelEditorLayer::get();
    if (!editor || !editor->m_levelSettings) return;
    editor->m_levelSettings->m_backgroundIndex = numero;
    editor->createBackground(numero);
    aviso(fmt::format("Fondo {}", numero));
}

// ---------- LEER PIEZAS ----------
// dice que ID, escala y canal de color tienen las piezas seleccionadas
static void verIds() {
    auto editor = LevelEditorLayer::get();
    if (!editor || !editor->m_editorUI) return;
    auto seleccion = editor->m_editorUI->getSelectedObjects();
    if (!seleccion || seleccion->count() == 0) { aviso("Selecciona piezas primero"); return; }

    struct Dato { int cuantos = 0; float minEsc = 1e9f, maxEsc = -1e9f; std::set<int> canales; };
    std::map<int, Dato> datos;
    for (auto obj : CCArrayExt<GameObject*>(seleccion)) {
        auto& d = datos[obj->m_objectID];
        d.cuantos++;
        float e = obj->getScale();
        d.minEsc = std::min(d.minEsc, e);
        d.maxEsc = std::max(d.maxEsc, e);
        if (obj->m_baseColor) d.canales.insert(obj->m_baseColor->m_colorID);
    }
    std::string texto;
    int lineas = 0;
    for (auto const& [id, d] : datos) {
        if (lineas++ >= 10) { texto += "...\n"; break; }
        std::string canales;
        for (int c : d.canales) canales += (canales.empty() ? "" : ",") + std::to_string(c);
        texto += fmt::format("ID {}  x{}  esc {:.2f}-{:.2f}  canal {}\n", id, d.cuantos, d.minEsc, d.maxEsc, canales);
    }
    FLAlertLayer::create(nullptr, "Piezas elegidas", texto, "OK", nullptr, 320.f)->show();
}

// ---------- MENU ----------
class Nerio : public CCLayer {
protected:
    CCNode* m_boton = nullptr;
    CCNode* m_panel = nullptr;
    CCPoint m_inicio;
    bool m_tocandoBoton = false;
    bool m_arrastrando = false;

    void boton(std::string const& t, float x, float y, float ancho, int tag, char const* fondo = "GJ_button_01.png") {
        auto caja = extension::CCScale9Sprite::create(fondo);
        caja->setContentSize({ancho, 28.f});
        caja->setPosition({x, y});
        caja->setTag(tag);
        auto label = CCLabelBMFont::create(t.c_str(), "bigFont.fnt");
        label->setScale(std::min(0.45f, (ancho - 12.f) / label->getContentSize().width));
        label->setPosition({ancho / 2, 16.f});
        caja->addChild(label);
        m_panel->addChild(caja);
    }

    static char const* si(bool v) { return v ? "SI" : "NO"; }

    // paginas: 0 inicio, 1 auto deco, 3 fondos
    void mostrar(int pagina) {
        m_panel->removeAllChildren();
        char const* titulos[4] = { "NERIO", "AUTO DECO", "", "FONDOS" };

        auto fondo = extension::CCScale9Sprite::create("GJ_square01.png");
        fondo->setContentSize({260.f, 270.f});
        fondo->setPosition({130.f, 135.f});
        m_panel->addChild(fondo);

        auto titulo = CCLabelBMFont::create(titulos[pagina], "goldFont.fnt");
        titulo->setScale(0.75f);
        titulo->setPosition({130.f, 248.f});
        m_panel->addChild(titulo);

        if (pagina == 0) {
            boton("AUTO DECO", 130.f, 195.f, 210.f, 11, "GJ_button_02.png");
            boton("Fondos", 130.f, 155.f, 210.f, 13);
            boton("VER IDS", 130.f, 115.f, 210.f, 14);
            boton("Cerrar", 130.f, 50.f, 120.f, 6, "GJ_button_06.png");
            return;
        }
        if (pagina == 1) {
            boton(fmt::format("Estilo: {}", ESTILOS[s_aj.estilo].nombre), 130.f, 212.f, 230.f, 20);
            boton(fmt::format("Brillo: {}", si(s_aj.glow)), 130.f, 181.f, 230.f, 21);
            boton(fmt::format("Engranajes: {}", si(s_aj.engranajes)), 130.f, 150.f, 230.f, 22);
            boton(fmt::format("Cadenas: {}", si(s_aj.cadenas)), 130.f, 119.f, 230.f, 23);
            boton(fmt::format("Acento: {}", ACENTOS[s_aj.acento].nombre), 130.f, 88.f, 230.f, 27);
            boton(s_aj.todoElNivel ? "Aplicar a: TODO" : "Aplicar a: SELECCION", 130.f, 57.f, 230.f, 24);
            boton("APLICAR", 72.f, 26.f, 104.f, 25, "GJ_button_02.png");
            boton("DESHACER", 188.f, 26.f, 104.f, 26, "GJ_button_06.png");
            return;
        }
        else {
            for (int i = 1; i <= 8; i++) {
                float x = i % 2 ? 72.f : 188.f;
                float y = 205.f - ((i - 1) / 2) * 36.f;
                boton(fmt::format("Fondo {}", i), x, y, 104.f, 100 + i);
            }
        }
        boton("Volver", 72.f, 16.f, 104.f, 7);
        boton("Cerrar", 188.f, 16.f, 104.f, 6, "GJ_button_06.png");
    }

    bool init() override {
        if (!CCLayer::init()) return false;
        auto win = CCDirector::get()->getWinSize();

        auto circulo = extension::CCScale9Sprite::create("GJ_button_02.png");
        circulo->setContentSize({38.f, 38.f});
        circulo->setAnchorPoint({0.f, 0.f});
        circulo->setPosition({10.f, win.height / 2});
        auto letra = CCLabelBMFont::create("N", "goldFont.fnt");
        letra->setPosition({19.f, 21.f});
        circulo->addChild(letra);
        m_boton = circulo;
        this->addChild(m_boton, 2);

        m_panel = CCNode::create();
        m_panel->setContentSize({260.f, 270.f});
        m_panel->setPosition({win.width / 2 - 130.f, win.height / 2 - 135.f});
        m_panel->setVisible(false);
        this->addChild(m_panel, 1);

        this->setTouchMode(kCCTouchesOneByOne);
        this->setTouchEnabled(true);
        this->scheduleUpdate();
        this->setVisible(false);
        return true;
    }

    // solo aparece dentro del editor
    void update(float) override {
        bool enEditor = LevelEditorLayer::get() != nullptr;
        if (!enEditor) m_panel->setVisible(false);
        this->setVisible(enEditor);
    }

    void registerWithTouchDispatcher() override {
        CCDirector::get()->getTouchDispatcher()->addTargetedDelegate(this, -500, true);
    }

    bool toca(CCNode* nodo, CCTouch* touch) {
        auto p = nodo->convertTouchToNodeSpace(touch);
        auto s = nodo->getContentSize();
        return p.x >= 0 && p.y >= 0 && p.x <= s.width && p.y <= s.height;
    }

    bool ccTouchBegan(CCTouch* touch, CCEvent*) override {
        if (!this->isVisible()) return false;
        m_inicio = touch->getLocation();
        m_arrastrando = false;
        m_tocandoBoton = toca(m_boton, touch);
        return m_tocandoBoton || (m_panel->isVisible() && toca(m_panel, touch));
    }

    void ccTouchMoved(CCTouch* touch, CCEvent*) override {
        if (!m_tocandoBoton) return;
        if (ccpDistance(m_inicio, touch->getLocation()) > 8.f) m_arrastrando = true;
        if (m_arrastrando) {
            auto p = touch->getLocation();
            m_boton->setPosition({p.x - 19.f, p.y - 19.f});
        }
    }

    void ccTouchEnded(CCTouch* touch, CCEvent*) override {
        if (m_tocandoBoton) {
            if (m_arrastrando) return;
            if (m_panel->isVisible()) m_panel->setVisible(false);
            else { mostrar(0); m_panel->setVisible(true); }
            return;
        }
        if (!m_panel->isVisible()) return;

        int elegido = 0;
        for (auto hijo : CCArrayExt<CCNode*>(m_panel->getChildren())) {
            if (hijo->getTag() > 0 && toca(hijo, touch)) elegido = hijo->getTag();
        }

        if (elegido == 6) m_panel->setVisible(false);
        else if (elegido == 7) mostrar(0);
        else if (elegido == 11) mostrar(1);
        else if (elegido == 13) mostrar(3);
        else if (elegido == 14) verIds();
        e
