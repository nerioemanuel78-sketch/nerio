#pragma once
#include <Geode/Geode.hpp>
#include <map>
#include <set>
#include <Geode/ui/OverlayManager.hpp>
#include <Geode/ui/Notification.hpp>
#include <algorithm>
#include <functional>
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
    { "Cristal azul", {90, 170, 255},  {40, 125, 255},  {0, 0, 0},      {38, 40, 100},  {0, 0, 0},      {0, 0, 0},    5, 4, true },
};

struct Ajustes {
    int estilo = 0;
    bool glow = true;
    bool engranajes = true;
    bool cadenas = true;
    bool todoElNivel = false;
    int acento = 0;   // 0 = el del estilo
    int densidad = 1; // 0 normal, 1 alta, 2 maxima (cuantas piezas lleva el estilo cristal)
};
static Ajustes s_aj;

// estilo que arma la IA (o las palabras clave) a partir de lo que escribes
static Estilo s_estiloIA = ESTILOS[0];
static bool s_usarIA = false;
static std::string s_nombreIA;

// receta de piezas que pide la IA: cada una va pegada a los bordes de TUS bloques (ia.hpp la llena y la aplica)
struct ItemReceta { int id; int donde; int cada; float escala; int giro; int canal; ZLayer capa; float desfase; int cuantos; };
static std::vector<ItemReceta> s_receta;
static bool s_baseIA = true;   // false: sin la linea y el brillo de siempre, solo lo que pida la IA
using FnCrear = std::function<void(int, CCPoint, float, int, ZLayer, float)>;
static void aplicarReceta(FnCrear const& crear, CCPoint pos, Celda c, bool const* libre, bool interior);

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
static std::vector<std::pair<Ref<GameObject>, int>> s_detalle;   // canal de detalle original (la textura del bloque)

static void deshacer(bool avisar) {
    auto editor = LevelEditorLayer::get();
    if (editor && editor == s_editor) {
        for (auto& obj : s_creados) editor->removeObject(obj, true);
        for (auto& [obj, canal] : s_recoloreados) {
            if (obj->m_baseColor) obj->m_baseColor->m_colorID = canal;
        }
        for (auto& [obj, canal] : s_detalle) {
            if (obj->m_detailColor) obj->m_detailColor->m_colorID = canal;
        }
    }
    bool habia = !s_creados.empty();
    s_creados.clear();
    s_recoloreados.clear();
    s_detalle.clear();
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

    auto const E = s_usarIA ? s_estiloIA : ESTILOS[s_aj.estilo];

    // todos los solidos del nivel: sirven para saber que lados quedan expuestos
    std::set<Celda> solidos;
    for (auto obj : CCArrayExt<GameObject*>(editor->m_objects)) {
        if (obj->m_objectType == GameObjectType::Solid) solidos.insert(casilla(obj->getPosition()));
    }

    std::vector<GameObject*> bloques, pinchos, pendientes;
    auto reparto = [&](GameObject* obj) {
        if (obj->m_objectType == GameObjectType::Solid) bloques.push_back(obj);
        else if (obj->m_objectType == GameObjectType::Hazard) pinchos.push_back(obj);
        else if (obj->m_objectType == GameObjectType::Slope) pendientes.push_back(obj);
    };
    if (s_aj.todoElNivel) {
        for (auto obj : CCArrayExt<GameObject*>(editor->m_objects)) reparto(obj);
    } else {
        auto seleccion = editor->m_editorUI->getSelectedObjects();
        if (seleccion) {
            for (auto obj : CCArrayExt<GameObject*>(seleccion)) reparto(obj);
        }
    }
    if (bloques.empty() && pinchos.empty() && pendientes.empty()) {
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
        // estilo cristal: la textura del bloque trae lineas de cuadricula en el canal de detalle; se igualan al relleno
        if (E.cristales && obj->m_detailColor) {
            s_detalle.push_back({ obj, obj->m_detailColor->m_colorID });
            obj->m_detailColor->m_colorID = canal;
        }
    };

    // arriba, derecha, abajo, izquierda
    int const dx[4] = { 0, 1, 0, -1 };
    int const dy[4] = { 1, 0, -1, 0 };
    constexpr float D = 25.f;   // separacion del brillo
    bool const base = !s_usarIA || s_baseIA;

    std::vector<Celda> engranajesPuestos;
    std::set<Celda> cadenasPuestas;
    std::vector<Celda> espiralesPuestas;
    auto solido = [&](int x, int y) { return solidos.count({ x, y }) > 0; };

    for (auto bloque : bloques) {
        auto pos = bloque->getPosition();
        auto c = casilla(pos);
        recolorear(bloque, C_RELLENO);

        bool libre[4];
        for (int i = 0; i < 4; i++) libre[i] = !solidos.count({ c.first + dx[i], c.second + dy[i] });
        bool interior = !(libre[0] || libre[1] || libre[2] || libre[3]);
        // si el bloque ya esta sobre el suelo (el suelo esta en y=90) no se decora hacia abajo
        if (pos.y - 15.f <= 91.f) libre[2] = false;

        // 1) linea fina brillante solo en los lados expuestos
        for (int i = 0; i < 4; i++) {
            if (!libre[i] || !base) continue;
            crear(468, ccp(pos.x + dx[i] * 14.f, pos.y + dy[i] * 14.f), (i % 2) * 90.f, C_LINEA, ZLayer::T1);
        }

        // 2) brillo suave hacia afuera, con esquinas donde dos lados expuestos se juntan
        if (s_aj.glow && base) {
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
            if (!E.cristales) crear(69, pos, 0.f, C_TENUE, ZLayer::B3);   // sin cuadricula en el estilo cristal
            // estilo cristal: el interior tambien es piedra (rocas girar al azar, casi todas las casillas)
            else {
                for (int n = 0; n < 1 + s_aj.densidad; n++) {
                    unsigned h = azar(c, 70 + n);
                    if (h % 5 == 0) continue;
                    crear(1647, ccp(pos.x + float(int(h % 20) - 10), pos.y + float(int((h >> 5) % 20) - 10)),
                          float((h >> 9) % 360), C_TENUE, ZLayer::T1, 1.4f + float((h >> 20) % 5) * 0.1f);
                }
            }
            // engranaje: pocos, siempre dentro de una masa de bloques de 3x3 y bien separados
            if (s_aj.engranajes && !E.cristales && azar(c, 1) % 10 == 0) {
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
        if (s_aj.cadenas && libre[2] && pos.y - 45.f >= 90.f && azar(c, 2) % E.cadenaCada == 0
            && !cadenasPuestas.count({ c.first - 1, c.second }) && !cadenasPuestas.count({ c.first + 1, c.second })) {
            cadenasPuestas.insert(c);
            crear(41, ccp(pos.x, pos.y - 30.f), 0.f, C_LINEA, ZLayer::B1);
        }

        // 5) luz pequena sobre el borde de arriba
        if (s_aj.glow && libre[0] && azar(c, 3) % E.luzCada == 0) {
            crear(1887, ccp(pos.x, pos.y + 15.f), 0.f, C_BRILLO, ZLayer::B2);
        }

        // 6) piezas que pidio la IA, siempre pegadas a un borde de este bloque
        if (s_usarIA && !s_receta.empty() && puestos < 15000) aplicarReceta(crear, pos, c, libre, interior);

        // 6) estilo cristal (leido de tu nivel): la "roca" oscura (ID 1647) se apila encimada y girada
        //    al azar a lo largo de TODOS los bordes expuestos; los destellos (1853) van pegados al
        //    borde y un resplandor suave azul queda detras
        if (E.cristales) {
            // todo pegado a los bordes libres: destellos (1853) al fondo, malla (1624/1626) encima,
            // roca (1647) en varias capas hacia afuera con huecos, y garritas (1448) sueltas
            int capas = 1 + s_aj.densidad;
            for (int i = 0; i < 4; i++) {
                if (!libre[i]) continue;
                bool horiz = (i % 2 == 0);
                auto punto = [&](float fuera, float lado) {
                    return ccp(pos.x + dx[i] * fuera + (horiz ? lado : 0.f), pos.y + dy[i] * fuera + (horiz ? 0.f : lado));
                };
                for (int k = 0; k < 2 + s_aj.densidad; k++) {
                    unsigned h = azar(c, 200 + i * 10 + k);
                    crear(1853, punto(8.f + float(h % 10), float(int((h >> 4) % 28) - 14)),
                          float((h >> 9) % 360), C_BRILLO, ZLayer::B3, 0.43f);
                }
                for (int m = 0; m < capas; m++) {
                    unsigned h = azar(c, 150 + i * 10 + m);
                    crear(h % 2 ? 1624 : 1626, punto(8.f + 10.f * m, float(int((h >> 4) % 20) - 10)),
                          float((h >> 9) % 360), C_TENUE, ZLayer::B3, 1.f);
                }
                for (int r = 0; r < capas + 1; r++) {
                    unsigned h = azar(c, 100 + i * 10 + r);
                    if (h % 4 == 0) continue;
                    crear(1647, punto(12.f + 14.f * r, float(int((h >> 4) % 24) - 12)),
                          float((h >> 9) % 360), C_TENUE, ZLayer::B2, 1.4f + float((h >> 20) % 5) * 0.1f);
                }
                if (azar(c, 60 + i) % (8 - 2 * s_aj.densidad) == 0)
                    crear(1448, punto(18.f, 0.f), float(azar(c, 65 + i) % 360), C_TENUE, ZLayer::B2, 1.19f);
            }
            // resplandor suave grande (ID 1888, el que tocaste: escala hasta 4.67) sobre bordes de arriba
            if (libre[0] && azar(c, 7) % 8 == 0)
                crear(1888, ccp(pos.x, pos.y + 16.f), 0.f, C_BRILLO, ZLayer::B3, 2.0f);
            // espiral oscura (ID 1058, escala 3.21 en tu nivel): rara, solo sobre masa interior
            if (interior && azar(c, 11) % 12 == 0) {
                bool cabe = true;
                for (int ax = -1; ax <= 1 && cabe; ax++)
                    for (int ay = -1; ay <= 1; ay++)
                        if (!solido(c.first + ax, c.second + ay)) { cabe = false; break; }
                for (auto const& g : espiralesPuestas) {
                    if (std::max(std::abs(g.first - c.first), std::abs(g.second - c.second)) < 10) cabe = false;
                }
                if (cabe) {
                    espiralesPuestas.push_back(c);
                    crear(1058, pos, float(azar(c, 12) % 360), C_TENUE, ZLayer::T1, 1.5f);
                }
            }
        }
    }

    // rampas (45 grados): mismo relleno que los bloques y su linea con el color del estilo,
    // asi no quedan blancas ni con su cuadricula clara
    for (auto rampa : pendientes) {
        recolorear(rampa, C_RELLENO);
        if (rampa->m_detailColor) {
            if (!E.cristales) s_detalle.push_back({ rampa, rampa->m_detailColor->m_colorID });
            rampa->m_detailColor->m_colorID = C_LINEA;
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
