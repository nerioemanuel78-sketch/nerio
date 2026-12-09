#include <Geode/Geode.hpp>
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

// Casilla de la cuadricula (30 unidades) en la que esta un punto
static std::pair<int, int> casilla(CCPoint p) {
    return { static_cast<int>(std::floor(p.x / 30.f)), static_cast<int>(std::floor(p.y / 30.f)) };
}

// estilo: 0 varas, 1 espinas, 2 cadenas, 3 engranajes
static void decorar(int estilo) {
    auto editor = LevelEditorLayer::get();
    if (!editor || !editor->m_editorUI) return;

    auto seleccion = editor->m_editorUI->getSelectedObjects();
    if (!seleccion || seleccion->count() == 0) {
        aviso("Primero selecciona una parte");
        return;
    }

    // se copia la seleccion antes de crear objetos nuevos
    std::vector<GameObject*> bloques;
    for (auto obj : CCArrayExt<GameObject*>(seleccion)) {
        if (obj->m_objectType == GameObjectType::Solid) bloques.push_back(obj);
    }
    std::sort(bloques.begin(), bloques.end(), [](GameObject* a, GameObject* b) {
        return a->getPositionX() < b->getPositionX();
    });

    std::set<std::pair<int, int>> ocupadas;
    for (auto obj : CCArrayExt<GameObject*>(editor->m_objects)) {
        ocupadas.insert(casilla(obj->getPosition()));
    }

    int puestos = 0;
    int n = 0;
    for (auto bloque : bloques) {
        auto pos = bloque->getPosition();
        int id = 0;
        CCPoint destino = pos;

        if (estilo == 3) {
            // engranaje centrado en el bloque, uno si y dos no
            if (n++ % 3 != 0) continue;
            id = 86;
        }
        else {
            // solo en caras libres: arriba (varas, espinas) o abajo (cadenas)
            float lado = estilo == 2 ? -30.f : 30.f;
            destino = ccp(pos.x, pos.y + lado);
            if (destino.y < 0.f || ocupadas.count(casilla(destino))) continue;

            if (estilo == 0) {
                if (n++ % 3 != 0) continue;
                id = 17;
            }
            else if (estilo == 1) {
                id = 18 + (n++ % 4);
            }
            else {
                if (n++ % 3 != 0) continue;
                id = 41;
            }
            ocupadas.insert(casilla(destino));
        }

        if (editor->createObject(id, destino, false)) puestos++;
    }

    aviso(puestos ? fmt::format("Nerio puso {} decos", puestos) : "No hay bloques con espacio libre");
}

static void cambiarFondo(int numero) {
    auto editor = LevelEditorLayer::get();
    if (!editor || !editor->m_levelSettings) return;
    editor->m_levelSettings->m_backgroundIndex = numero;
    editor->createBackground(numero);
    aviso(fmt::format("Fondo {}", numero));
}

// ---------- GLOW ----------
struct AjustesGlow {
    int color = 0;
    int tamano = 1;          // 0 pequeno, 1 medio, 2 grande
    float distancia = 25.f;  // separacion entre el centro del bloque y el glow
    int giroEsquina = 0;
};
static AjustesGlow s_glow;

static char const* NOMBRES_COLOR[5] = { "Azul", "Rojo", "Morado", "Verde", "Blanco" };
static ccColor3B const COLORES[5] = {
    {0, 140, 255}, {255, 30, 40}, {170, 40, 255}, {40, 255, 110}, {255, 255, 255}
};
static char const* NOMBRES_TAMANO[3] = { "Pequeno", "Medio", "Grande" };

static void ponerGlow() {
    auto editor = LevelEditorLayer::get();
    if (!editor || !editor->m_editorUI || !editor->m_effectManager) return;

    auto seleccion = editor->m_editorUI->getSelectedObjects();
    if (!seleccion || seleccion->count() == 0) {
        aviso("Primero selecciona una parte");
        return;
    }
    std::vector<GameObject*> bloques;
    for (auto obj : CCArrayExt<GameObject*>(seleccion)) {
        if (obj->m_objectType == GameObjectType::Solid) bloques.push_back(obj);
    }
    if (bloques.empty()) {
        aviso("Selecciona bloques solidos");
        return;
    }

    // solo los bloques solidos tapan un borde
    std::set<std::pair<int, int>> solidos;
    for (auto obj : CCArrayExt<GameObject*>(editor->m_objects)) {
        if (obj->m_objectType == GameObjectType::Solid) solidos.insert(casilla(obj->getPosition()));
    }

    // canal de color propio (901-905) con Blending
    int canal = 901 + s_glow.color;
    if (auto accion = editor->m_effectManager->getColorAction(canal)) {
        accion->m_color = COLORES[s_glow.color];
        accion->m_fromColor = COLORES[s_glow.color];
        accion->m_blending = true;
    }

    int const rectos[3] = { 1292, 503, 1011 };
    int const esquinas[3] = { 1009, 504, 1012 };
    int puestos = 0;

    auto crear = [&](int id, CCPoint pos, float giro) {
        auto obj = editor->createObject(id, pos, false);
        if (!obj) return;
        obj->setRotation(giro);
        if (obj->m_baseColor) obj->m_baseColor->m_colorID = canal;
        obj->m_zLayer = ZLayer::B2;
        puestos++;
    };

    float d = s_glow.distancia;
    // arriba, derecha, abajo, izquierda
    int const dx[4] = { 0, 1, 0, -1 };
    int const dy[4] = { 1, 0, -1, 0 };

    for (auto bloque : bloques) {
        auto pos = bloque->getPosition();
        auto c = casilla(pos);
        bool libre[4];
        for (int i = 0; i < 4; i++) {
            libre[i] = !solidos.count({ c.first + dx[i], c.second + dy[i] });
            if (libre[i]) crear(rectos[s_glow.tamano], ccp(pos.x + dx[i] * d, pos.y + dy[i] * d), i * 90.f);
        }
        // esquinas exteriores: dos lados seguidos libres
        for (int i = 0; i < 4; i++) {
            int j = (i + 1) % 4;
            if (!libre[i] || !libre[j]) continue;
            auto p = ccp(pos.x + (dx[i] + dx[j]) * d, pos.y + (dy[i] + dy[j]) * d);
            crear(esquinas[s_glow.tamano], p, ((i + 1 + s_glow.giroEsquina) % 4) * 90.f);
        }
    }

    aviso(fmt::format("Nerio puso {} glows", puestos));
}

// ---------- ESTRUCTURA CRISTAL ----------
static void crearCristal() {
    auto editor = LevelEditorLayer::get();
    if (!editor || !editor->m_editorUI || !editor->m_effectManager) return;

    auto seleccion = editor->m_editorUI->getSelectedObjects();
    if (!seleccion || seleccion->count() != 1) {
        aviso("Selecciona UN solo bloque como punto de inicio");
        return;
    }
    auto marca = static_cast<GameObject*>(seleccion->objectAtIndex(0));
    // la estructura empieza dos casillas a la derecha del bloque marcado
    CCPoint base = ccp(marca->getPositionX() + 60.f, marca->getPositionY());

    auto color = [&](int canal, ccColor3B c, bool blending) {
        if (auto accion = editor->m_effectManager->getColorAction(canal)) {
            accion->m_color = c;
            accion->m_fromColor = c;
            accion->m_blending = blending;
        }
    };
    color(905, {255, 255, 255}, true);   // glow
    color(906, {255, 255, 255}, false);  // lineas blancas
    color(907, {55, 55, 55}, false);     // lineas apagadas

    int puestos = 0;
    // todo es decoracion: No Touch, no choca con el jugador
    auto crear = [&](int id, float col, float fila, float mx, float my, float giro, int canal, ZLayer capa) {
        auto obj = editor->createObject(id, ccp(base.x + col * 30.f + mx, base.y + fila * 30.f + my), false);
        if (!obj) return;
        obj->setRotation(giro);
        obj->m_isNoTouch = true;
        if (obj->m_baseColor) obj->m_baseColor->m_colorID = canal;
        obj->m_zLayer = capa;
        puestos++;
    };

    // edificio de 7 x 6 con una puerta en el centro
    auto lleno = [](int col, int fila) {
        if (col < 0 || col > 6 || fila < 0 || fila > 5) return false;
        return !(col == 3 && fila <= 3);
    };

    int const dx[4] = { 0, 1, 0, -1 };
    int const dy[4] = { 1, 0, -1, 0 };

    for (int col = 0; col <= 6; col++) {
        for (int fila = 0; fila <= 5; fila++) {
            if (!lleno(col, fila)) continue;

            bool libre[4];
            for (int i = 0; i < 4; i++) {
                libre[i] = !lleno(col + dx[i], fila + dy[i]);
                if (fila == 0 && i == 2) libre[i] = false;  // sin glow bajo el suelo
            }
            bool borde = libre[0] || libre[1] || libre[2] || libre[3];
            crear(1, col, fila, 0.f, 0.f, 0.f, borde ? 906 : 907, ZLayer::B1);

            for (int i = 0; i < 4; i++) {
                if (libre[i]) crear(503, col, fila, dx[i] * 25.f, dy[i] * 25.f, i * 90.f, 905, ZLayer::B2);
                int j = (i + 1) % 4;
                if (libre[i] && libre[j]) {
                    crear(504, col, fila, (dx[i] + dx[j]) * 25.f, (dy[i] + dy[j]) * 25.f,
                          ((i + 1) % 4) * 90.f, 905, ZLayer::B2);
                }
            }
        }
    }

    // tres triangulos sobre el techo, cada uno con su luz
    for (int col : { 1, 3, 5 }) {
        crear(1887, col, 6, 0.f, 0.f, 0.f, 905, ZLayer::B2);
        crear(8, col, 6, 0.f, 0.f, 0.f, 906, ZLayer::T1);
    }
    // picos de los lados, apoyados en el suelo
    crear(8, -1, 0, 0.f, 0.f, 0.f, 906, ZLayer::T1);
    crear(8, 7, 0, 0.f, 0.f, 0.f, 906, ZLayer::T1);

    // engranajes sobre las paredes
    crear(86, 1, 1, 0.f, 0.f, 0.f, 906, ZLayer::T1);
    crear(86, 5, 1, 0.f, 0.f, 0.f, 906, ZLayer::T1);

    // cadena y luces de la puerta
    for (int fila = 0; fila <= 3; fila++) {
        crear(41, 3, fila, 0.f, 0.f, 0.f, 906, ZLayer::T1);
    }
    crear(1887, 3, 1, 0.f, 0.f, 0.f, 905, ZLayer::B2);

    aviso(fmt::format("Cristal listo: {} objetos", puestos));
}

// ---------- ESTILO TECH AZUL ----------
static void ponerTech() {
    auto editor = LevelEditorLayer::get();
    if (!editor || !editor->m_editorUI || !editor->m_effectManager) return;

    auto seleccion = editor->m_editorUI->getSelectedObjects();
    if (!seleccion || seleccion->count() == 0) {
        aviso("Primero selecciona una parte");
        return;
    }
    std::vector<GameObject*> bloques;
    std::vector<GameObject*> pinchos;
    for (auto obj : CCArrayExt<GameObject*>(seleccion)) {
        if (obj->m_objectType == GameObjectType::Solid) bloques.push_back(obj);
        else if (obj->m_objectType == GameObjectType::Hazard) pinchos.push_back(obj);
    }
    std::sort(bloques.begin(), bloques.end(), [](GameObject* a, GameObject* b) {
        if (a->getPositionX() != b->getPositionX()) return a->getPositionX() < b->getPositionX();
        return a->getPositionY() < b->getPositionY();
    });

    std::set<std::pair<int, int>> ocupadas;
    for (auto obj : CCArrayExt<GameObject*>(editor->m_objects)) {
        ocupadas.insert(casilla(obj->getPosition()));
    }

    auto color = [&](int canal, ccColor3B c, bool blending) {
        if (auto accion = editor->m_effectManager->getColorAction(canal)) {
            accion->m_color = c;
            accion->m_fromColor = c;
            accion->m_blending = blending;
        }
    };
    color(910, {110, 200, 255}, false);  // lineas azul claro
    color(911, {0, 150, 255}, true);     // luz azul
    color(1000, {30, 80, 200}, false);   // fondo del nivel
    color(1001, {5, 15, 55}, false);     // suelo

    int puestos = 0;
    auto crear = [&](int id, CCPoint pos, int canal, ZLayer capa) {
        auto obj = editor->createObject(id, pos, false);
        if (!obj) return;
        obj->m_isNoTouch = true;
        if (obj->m_baseColor) obj->m_baseColor->m_colorID = canal;
        obj->m_zLayer = capa;
        puestos++;
    };

    int n = 0;
    for (auto bloque : bloques) {
        auto pos = bloque->getPosition();
        auto c = casilla(pos);
        if (bloque->m_baseColor) bloque->m_baseColor->m_colorID = 910;

        // engranaje con luz, montado sobre el bloque
        if (n % 5 == 0) {
            crear(1886, pos, 911, ZLayer::B2);
            crear(86, pos, 910, ZLayer::T1);
        }
        // cadena que cuelga si abajo esta libre
        auto abajo = ccp(pos.x, pos.y - 30.f);
        if (n % 4 == 2 && abajo.y > 0.f && !ocupadas.count({ c.first, c.second - 1 })) {
            crear(41, abajo, 910, ZLayer::B1);
        }
        // luz pequena sobre el borde de arriba
        if (n % 3 == 1 && !ocupadas.count({ c.first, c.second + 1 })) {
            crear(1887, ccp(pos.x, pos.y + 15.f), 911, ZLayer::B2);
        }
        n++;
    }

    // los pinchos quedan azules y con resplandor
    for (auto pincho : pinchos) {
        if (pincho->m_baseColor) pincho->m_baseColor->m_colorID = 910;
        crear(1886, pincho->getPosition(), 911, ZLayer::B2);
    }

    aviso(puestos ? fmt::format("Tech listo: {} decos", puestos) : "Selecciona bloques o pinchos");
}

class Nerio : public CCLayer {
protected:
    CCNode* m_boton = nullptr;
    CCNode* m_panel = nullptr;
    CCPoint m_inicio;
    int m_pagina = 0;
    bool m_tocandoBoton = false;
    bool m_arrastrando = false;

    void boton(std::string const& t, float x, float y, float ancho, int tag, char const* fondo = "GJ_button_01.png") {
        auto caja = extension::CCScale9Sprite::create(fondo);
        caja->setContentSize({ancho, 30.f});
        caja->setPosition({x, y});
        caja->setTag(tag);
        auto label = CCLabelBMFont::create(t.c_str(), "bigFont.fnt");
        label->setScale(std::min(0.5f, (ancho - 12.f) / label->getContentSize().width));
        label->setPosition({ancho / 2, 17.f});
        caja->addChild(label);
        m_panel->addChild(caja);
    }

    // paginas: 0 inicio, 1 glow, 2 detalles, 3 fondos
    void mostrar(int pagina) {
        m_pagina = pagina;
        m_panel->removeAllChildren();
        char const* titulos[4] = { "NERIO", "GLOW", "DETALLES", "FONDOS" };

        auto fondo = extension::CCScale9Sprite::create("GJ_square01.png");
        fondo->setContentSize({260.f, 240.f});
        fondo->setPosition({130.f, 120.f});
        m_panel->addChild(fondo);

        auto titulo = CCLabelBMFont::create(titulos[pagina], "goldFont.fnt");
        titulo->setScale(0.8f);
        titulo->setPosition({130.f, 218.f});
        m_panel->addChild(titulo);

        if (pagina == 0) {
            boton("CRISTAL", 130.f, 180.f, 200.f, 30, "GJ_button_02.png");
            boton("TECH AZUL", 130.f, 148.f, 200.f, 31, "GJ_button_02.png");
            boton("Glow", 130.f, 116.f, 200.f, 11);
            boton("Detalles", 130.f, 84.f, 200.f, 12);
            boton("Fondos", 130.f, 52.f, 200.f, 13);
            boton("Cerrar", 130.f, 19.f, 120.f, 6, "GJ_button_06.png");
            return;
        }
        if (pagina == 1) {
            boton(fmt::format("Color: {}", NOMBRES_COLOR[s_glow.color]), 130.f, 183.f, 220.f, 20);
            boton(fmt::format("Tamano: {}", NOMBRES_TAMANO[s_glow.tamano]), 130.f, 149.f, 220.f, 21);
            boton("-", 40.f, 115.f, 40.f, 22);
            boton(fmt::format("Distancia {:.1f}", s_glow.distancia), 130.f, 115.f, 130.f, 0, "GJ_button_04.png");
            boton("+", 220.f, 115.f, 40.f, 23);
            boton("Girar esquinas", 130.f, 81.f, 220.f, 24);
            boton("APLICAR", 130.f, 47.f, 220.f, 25, "GJ_button_02.png");
        }
        else if (pagina == 2) {
            boton("Varas", 130.f, 175.f, 200.f, 1);
            boton("Espinas", 130.f, 140.f, 200.f, 2);
            boton("Cadenas", 130.f, 105.f, 200.f, 3);
            boton("Engranajes", 130.f, 70.f, 200.f, 4);
        }
        else {
            for (int i = 1; i <= 8; i++) {
                float x = i % 2 ? 72.f : 188.f;
                float y = 180.f - ((i - 1) / 2) * 36.f;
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
        m_panel->setContentSize({260.f, 240.f});
        m_panel->setPosition({win.width / 2 - 130.f, win.height / 2 - 120.f});
        m_panel->setVisible(false);
        this->addChild(m_panel, 1);

        this->setTouchMode(kCCTouchesOneByOne);
        this->setTouchEnabled(true);
        this->scheduleUpdate();
        this->setVisible(false);
        return true;
    }

    // el boton solo aparece dentro del editor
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

        if (elegido >= 1 && elegido <= 4) decorar(elegido - 1);
        else if (elegido == 6) m_panel->setVisible(false);
        else if (elegido == 7) mostrar(0);
        else if (elegido >= 11 && elegido <= 13) mostrar(elegido - 10);
        else if (elegido == 20) { s_glow.color = (s_glow.color + 1) % 5; mostrar(1); }
        else if (elegido == 21) { s_glow.tamano = (s_glow.tamano + 1) % 3; mostrar(1); }
        else if (elegido == 22) { s_glow.distancia = std::max(0.f, s_glow.distancia - 2.5f); mostrar(1); }
        else if (elegido == 23) { s_glow.distancia = std::min(60.f, s_glow.distancia + 2.5f); mostrar(1); }
        else if (elegido == 24) { s_glow.giroEsquina = (s_glow.giroEsquina + 1) % 4; aviso("Esquinas giradas"); }
        else if (elegido == 25) ponerGlow();
        else if (elegido == 30) crearCristal();
        else if (elegido == 31) ponerTech();
        else if (elegido > 100) cambiarFondo(elegido - 100);
    }

public:
    static Nerio* create() {
        auto ret = new Nerio();
        if (ret->init()) {
            ret->autorelease();
            return ret;
        }
        delete ret;
        return nullptr;
    }
};

$on_game(TexturesLoaded) {
    queueInMainThread([] {
        auto overlay = OverlayManager::get();
        if (!overlay->getChildByID("nerio"_spr)) {
            auto menu = Nerio::create();
            menu->setID("nerio"_spr);
            overlay->addChild(menu);
        }
    });
}
