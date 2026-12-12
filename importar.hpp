#pragma once
#include "deco.hpp"
#include <fstream>
#include <sstream>

// ---------- IMPORTAR DECO DESDE UN ARCHIVO .gdlvl ----------
// Lee un nivel guardado (.gdlvl), copia sus piezas de decoracion a tu nivel y reproduce sus colores.
// Los canales de color 1..69 del archivo se pasan a 931..999 para no tocar los colores de TU nivel.

static std::vector<Ref<GameObject>> s_importados;
static bool s_soloDeco = true;   // true: solo se quedan las piezas de decoracion, no bloques, pinchos, portales ni orbes

static std::vector<std::string> partir(std::string const& s, char sep) {
    std::vector<std::string> r;
    std::string cur;
    for (char ch : s) {
        if (ch == sep) { r.push_back(cur); cur.clear(); }
        else cur += ch;
    }
    r.push_back(cur);
    return r;
}

static void colorImp(LevelEditorLayer* editor, int canal, ccColor3B c, bool blending, int& fila) {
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
        // trigger de color real, apilado lejos de los de AUTO DECO
        if (auto obj = editor->createObject(899, ccp(-60.f, 15.f + 30.f * (20 + fila++)), false)) {
            if (auto t = typeinfo_cast<EffectGameObject*>(obj)) {
                t->m_targetGroupID = canal;
                t->m_triggerTargetColor = c;
                t->m_duration = 0.f;
                t->m_usesBlending = blending;
                t->m_opacity = 1.f;
            }
            s_importados.push_back(obj);
        }
    }
}

static void quitarImportado(bool avisar) {
    auto editor = LevelEditorLayer::get();
    if (editor) {
        for (auto& obj : s_importados) editor->removeObject(obj, true);
    }
    bool habia = !s_importados.empty();
    s_importados.clear();
    if (avisar) aviso(habia ? "Importado quitado" : "No hay nada importado");
}

static void rutaImportar() {
    FLAlertLayer::create(nullptr, "Donde poner el archivo",
        fmt::format("Copia tu archivo en esta carpeta, ponle de nombre deco.gdlvl y vuelve a tocar IMPORTAR:\n{}",
                    Mod::get()->getSaveDir().string()),
        "OK", nullptr, 340.f)->show();
}

static std::string rutaDeco() {
    return Mod::get()->getSaveDir().string() + "/deco.gdlvl";
}

static void importarDeco() {
    auto editor = LevelEditorLayer::get();
    if (!editor || !editor->m_objectLayer) return;

    std::ifstream in(rutaDeco(), std::ios::binary);
    if (!in) { rutaImportar(); return; }
    std::stringstream ss;
    ss << in.rdbuf();
    std::string raw = ss.str();
    while (!raw.empty() && std::isspace(static_cast<unsigned char>(raw.back()))) raw.pop_back();

    // archivo -> xml -> texto de objetos (cada capa es base64 + gzip)
    std::string xml = ZipUtils::decompressString(raw, false, 11);
    std::string nivel;
    auto a = xml.find("<k>k4</k><s>");
    if (a != std::string::npos) {
        a += 12;
        auto b = xml.find("</s>", a);
        if (b == std::string::npos) { aviso("Archivo raro"); return; }
        nivel = ZipUtils::decompressString(xml.substr(a, b - a), false, 11);
    } else {
        nivel = xml;
    }
    auto corte = nivel.find(';');
    if (nivel.empty() || corte == std::string::npos) { aviso("No pude leer el nivel"); return; }

    quitarImportado(false);   // volver a importar reemplaza lo anterior

    // colores del archivo
    int fila = 0;
    std::string cabecera = nivel.substr(0, corte);
    auto ini = cabecera.find("kS38,");
    if (ini != std::string::npos) {
        auto fin = cabecera.find(',', ini + 5);
        std::string lista = cabecera.substr(ini + 5, fin == std::string::npos ? std::string::npos : fin - (ini + 5));
        for (auto const& entrada : partir(lista, '|')) {
            auto t = partir(entrada, '_');
            std::map<int, int> d;
            for (size_t i = 0; i + 1 < t.size(); i += 2) d[std::atoi(t[i].c_str())] = std::atoi(t[i + 1].c_str());
            if (!d.count(6)) continue;
            int canal = d[6];
            ccColor3B col = { static_cast<GLubyte>(d[1]), static_cast<GLubyte>(d[2]), static_cast<GLubyte>(d[3]) };
            bool mezcla = d.count(5) && d[5] == 1;
            if (canal >= 1 && canal <= 69) colorImp(editor, canal + 930, col, mezcla, fila);
            else if (canal == 1000 || canal == 1001) colorImp(editor, canal, col, false, fila);
        }
    }

    // piezas: se descartan triggers y se mide la caja para centrarlas en pantalla
    std::vector<std::vector<std::string>> piezas;
    float minx = 1e9f, maxx = -1e9f, miny = 1e9f, maxy = -1e9f;
    for (auto const& o : partir(nivel.substr(corte + 1), ';')) {
        if (o.empty()) continue;
        auto f = partir(o, ',');
        bool trigger = false;
        float x = 0.f, y = 0.f;
        for (size_t i = 0; i + 1 < f.size(); i += 2) {
            if (f[i] == "36" && f[i + 1] == "1") trigger = true;
            if (f[i] == "2") x = static_cast<float>(std::atof(f[i + 1].c_str()));
            if (f[i] == "3") y = static_cast<float>(std::atof(f[i + 1].c_str()));
        }
        if (trigger) continue;
        minx = std::min(minx, x); maxx = std::max(maxx, x);
        miny = std::min(miny, y); maxy = std::max(maxy, y);
        piezas.push_back(std::move(f));
    }
    if (piezas.empty()) { aviso("El archivo no tiene piezas"); return; }

    auto win = CCDirector::get()->getWinSize();
    auto centro = editor->m_objectLayer->convertToNodeSpace(ccp(win.width / 2, win.height / 2));
    float movX = centro.x - (minx + maxx) / 2.f;
    float movY = centro.y - (miny + maxy) / 2.f;

    std::string salida;
    for (auto const& f : piezas) {
        for (size_t i = 0; i + 1 < f.size(); i += 2) {
            std::string const& k = f[i];
            if (k == "57" || k == "108") continue;   // grupos: no chocar con los de tu nivel
            std::string v = f[i + 1];
            if (k == "2") v = std::to_string(std::atof(v.c_str()) + movX);
            else if (k == "3") v = std::to_string(std::atof(v.c_str()) + movY);
            else if (k == "21" || k == "22") {
                int c = std::atoi(v.c_str());
                if (c >= 1 && c <= 69) v = std::to_string(c + 930);
            }
            salida += k + "," + v + ",";
        }
        if (!salida.empty() && salida.back() == ',') salida.pop_back();
        salida += ";";
    }

    auto lote = editor->createObjectsFromString(salida, true, true);
    int n = 0, quitadas = 0;
    if (lote) {
        std::vector<Ref<GameObject>> todas;
        for (auto obj : CCArrayExt<GameObject*>(lote)) todas.push_back(obj);
        for (auto& obj : todas) {
            if (s_soloDeco && obj->m_objectType != GameObjectType::Decoration) {
                editor->removeObject(obj, true);   // era del juego (bloque, pincho, portal...), no deco
                quitadas++;
            } else {
                s_importados.push_back(obj);
                n++;
            }
        }
    }
    if (quitadas > 0) aviso(fmt::format("{} piezas de deco ({} del juego quitadas)", n, quitadas));
    else aviso(fmt::format("{} piezas importadas", n));
}
