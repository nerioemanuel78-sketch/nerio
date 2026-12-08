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

class Nerio : public CCLayer {
protected:
    CCNode* m_boton = nullptr;
    CCNode* m_deco = nullptr;
    CCNode* m_fondos = nullptr;
    CCPoint m_inicio;
    bool m_tocandoBoton = false;
    bool m_arrastrando = false;

    CCLabelBMFont* texto(char const* t, CCNode* padre, float x, float y, float escala, int tag = 0) {
        auto label = CCLabelBMFont::create(t, "bigFont.fnt");
        label->setScale(escala);
        label->setPosition({x, y});
        label->setTag(tag);
        padre->addChild(label, 1);
        return label;
    }

    CCNode* panel(char const* titulo) {
        auto win = CCDirector::get()->getWinSize();
        auto p = CCLayerColor::create({40, 0, 70, 225}, 200.f, 210.f);
        p->setPosition({win.width / 2 - 100.f, win.height / 2 - 105.f});
        texto(titulo, p, 100.f, 192.f, 0.6f);
        p->setVisible(false);
        this->addChild(p, 1);
        return p;
    }

    bool init() override {
        if (!CCLayer::init()) return false;
        auto win = CCDirector::get()->getWinSize();

        m_boton = CCLayerColor::create({90, 0, 160, 220}, 36.f, 36.f);
        m_boton->setPosition({10.f, win.height / 2});
        texto("N", m_boton, 18.f, 18.f, 0.7f);
        this->addChild(m_boton, 2);

        m_deco = panel("NERIO");
        texto("Varas", m_deco, 100.f, 158.f, 0.5f, 1);
        texto("Espinas", m_deco, 100.f, 128.f, 0.5f, 2);
        texto("Cadenas", m_deco, 100.f, 98.f, 0.5f, 3);
        texto("Engranajes", m_deco, 100.f, 68.f, 0.5f, 4);
        texto("Fondos >", m_deco, 100.f, 38.f, 0.5f, 5);
        texto("Cerrar", m_deco, 100.f, 12.f, 0.4f, 6);

        m_fondos = panel("FONDOS");
        for (int i = 1; i <= 8; i++) {
            float x = i % 2 ? 55.f : 145.f;
            float y = 158.f - ((i - 1) / 2) * 30.f;
            texto(fmt::format("Fondo {}", i).c_str(), m_fondos, x, y, 0.4f, 100 + i);
        }
        texto("< Volver", m_fondos, 100.f, 38.f, 0.5f, 7);
        texto("Cerrar", m_fondos, 100.f, 12.f, 0.4f, 6);

        this->setTouchMode(kCCTouchesOneByOne);
        this->setTouchEnabled(true);
        this->scheduleUpdate();
        this->setVisible(false);
        return true;
    }

    // el boton solo aparece dentro del editor
    void update(float) override {
        bool enEditor = LevelEditorLayer::get() != nullptr;
        if (!enEditor) {
            m_deco->setVisible(false);
            m_fondos->setVisible(false);
        }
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

    CCNode* abierto() {
        if (m_deco->isVisible()) return m_deco;
        if (m_fondos->isVisible()) return m_fondos;
        return nullptr;
    }

    bool ccTouchBegan(CCTouch* touch, CCEvent*) override {
        if (!this->isVisible()) return false;
        m_inicio = touch->getLocation();
        m_arrastrando = false;
        m_tocandoBoton = toca(m_boton, touch);
        return m_tocandoBoton || (abierto() && toca(abierto(), touch));
    }

    void ccTouchMoved(CCTouch* touch, CCEvent*) override {
        if (!m_tocandoBoton) return;
        if (ccpDistance(m_inicio, touch->getLocation()) > 8.f) m_arrastrando = true;
        if (m_arrastrando) {
            auto p = touch->getLocation();
            m_boton->setPosition({p.x - 18.f, p.y - 18.f});
        }
    }

    void ccTouchEnded(CCTouch* touch, CCEvent*) override {
        auto actual = abierto();
        if (m_tocandoBoton) {
            if (m_arrastrando) return;
            if (actual) actual->setVisible(false);
            else m_deco->setVisible(true);
            return;
        }
        if (!actual) return;

        int elegido = 0;
        for (auto hijo : CCArrayExt<CCNode*>(actual->getChildren())) {
            if (hijo->getTag() > 0 && toca(hijo, touch)) elegido = hijo->getTag();
        }

        if (elegido >= 1 && elegido <= 4) decorar(elegido - 1);
        else if (elegido == 5) { m_deco->setVisible(false); m_fondos->setVisible(true); }
        else if (elegido == 6) actual->setVisible(false);
        else if (elegido == 7) { m_fondos->setVisible(false); m_deco->setVisible(true); }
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
