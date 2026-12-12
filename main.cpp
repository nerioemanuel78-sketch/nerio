#include "ia.hpp"
#include <Geode/ui/OverlayManager.hpp>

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
        char const* titulos[5] = { "NERIO", "AUTO DECO", "", "FONDOS", "IMPORTAR" };

        auto fondo = extension::CCScale9Sprite::create("GJ_square01.png");
        fondo->setContentSize({260.f, 270.f});
        fondo->setPosition({130.f, 135.f});
        m_panel->addChild(fondo);

        auto titulo = CCLabelBMFont::create(titulos[pagina], "goldFont.fnt");
        titulo->setScale(0.75f);
        titulo->setPosition({130.f, 248.f});
        m_panel->addChild(titulo);

        if (pagina == 0) {
            boton("IA NERIO", 130.f, 214.f, 210.f, 16, "GJ_button_02.png");
            boton("AUTO DECO", 130.f, 178.f, 210.f, 11, "GJ_button_02.png");
            boton("IMPORTAR", 130.f, 142.f, 210.f, 15, "GJ_button_02.png");
            boton("Fondos", 130.f, 106.f, 210.f, 13);
            boton("VER IDS", 130.f, 70.f, 210.f, 14);
            boton("Cerrar", 130.f, 30.f, 120.f, 6, "GJ_button_06.png");
            return;
        }
        if (pagina == 1) {
            char const* dens[3] = { "normal", "alta", "maxima" };
            boton(fmt::format("Estilo: {}", s_usarIA ? s_estiloIA.nombre : ESTILOS[s_aj.estilo].nombre), 130.f, 218.f, 230.f, 20);
            boton(fmt::format("Brillo: {}", si(s_aj.glow)), 130.f, 191.f, 230.f, 21);
            boton(fmt::format("Engranajes: {}", si(s_aj.engranajes)), 130.f, 164.f, 230.f, 22);
            boton(fmt::format("Cadenas: {}", si(s_aj.cadenas)), 130.f, 137.f, 230.f, 23);
            boton(fmt::format("Acento: {}", ACENTOS[s_aj.acento].nombre), 130.f, 110.f, 230.f, 27);
            boton(fmt::format("Densidad: {}", dens[s_aj.densidad]), 130.f, 83.f, 230.f, 28);
            boton(s_aj.todoElNivel ? "Aplicar a: TODO" : "Aplicar a: SELECCION", 130.f, 56.f, 230.f, 24);
            boton("APLICAR", 72.f, 26.f, 104.f, 25, "GJ_button_02.png");
            boton("DESHACER", 188.f, 26.f, 104.f, 26, "GJ_button_06.png");
            return;
        }
        else if (pagina == 4) {
            boton("IMPORTAR AQUI", 130.f, 200.f, 230.f, 40, "GJ_button_02.png");
            boton("QUITAR IMPORTADO", 130.f, 160.f, 230.f, 41, "GJ_button_06.png");
            boton("DONDE PONER EL ARCHIVO", 130.f, 120.f, 230.f, 42);
            boton(fmt::format("Solo deco: {}", si(s_soloDeco)), 130.f, 80.f, 230.f, 43);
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
        else if (elegido == 15) mostrar(4);
        else if (elegido == 16) { m_panel->setVisible(false); if (auto p = IAPopup::create()) p->show(); }
        else if (elegido == 40) importarDeco();
        else if (elegido == 41) quitarImportado(true);
        else if (elegido == 42) rutaImportar();
        else if (elegido == 43) { s_soloDeco = !s_soloDeco; mostrar(4); }
        else if (elegido == 20) { if (s_usarIA) s_usarIA = false; else s_aj.estilo = (s_aj.estilo + 1) % 8; mostrar(1); }
        else if (elegido == 21) { s_aj.glow = !s_aj.glow; mostrar(1); }
        else if (elegido == 22) { s_aj.engranajes = !s_aj.engranajes; mostrar(1); }
        else if (elegido == 23) { s_aj.cadenas = !s_aj.cadenas; mostrar(1); }
        else if (elegido == 24) { s_aj.todoElNivel = !s_aj.todoElNivel; mostrar(1); }
        else if (elegido == 28) { s_aj.densidad = (s_aj.densidad + 1) % 3; mostrar(1); }
        else if (elegido == 27) { s_aj.acento = (s_aj.acento + 1) % 6; mostrar(1); }
        else if (elegido == 25) autoDeco();
        else if (elegido == 26) deshacer(true);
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
