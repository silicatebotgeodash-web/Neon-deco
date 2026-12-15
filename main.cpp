// Neon Deco - auto deco di editor GD (Geode 6.x / GD 2.2091). Style: Dash & Fingerdash.
// Deco memakai OBJECT ASLI dari contoh (template) yang kamu simpan, ditempel otomatis di ATAS block.
#include <Geode/Geode.hpp>
#include <Geode/modify/EditorUI.hpp>
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <map>
#include <random>
#include <set>
#include <string>
#include <utility>
#include <vector>

using namespace geode::prelude;

// ============================================================ BEGIN LOGIC (tanpa API GD)
static constexpr int NEON_SLAB_ID = 40;   // slab, dipakai untuk garis glow neon
enum NeonCh : int { CH_EDGE = 1, CH_GLOW = 2, CH_WHITE = 3, CH_PAL = 4 }; // palet: CH_PAL..CH_PAL+5
static int g_neonBase = 900;              // Dash: 901-909, Fingerdash: 911-919

struct DecoOpts { int style = 0; bool glow = true; bool orb = false; unsigned seed = 1; };

static std::vector<std::string> splitStr(std::string const& s, char d) {
    std::vector<std::string> v; std::string cur;
    for (char c : s) { if (c == d) { v.push_back(cur); cur.clear(); } else cur += c; }
    v.push_back(cur);
    return v;
}
static std::string joinStr(std::vector<std::string> const& v, char d) {
    std::string r;
    for (size_t i = 0; i < v.size(); i++) { if (i) r += d; r += v[i]; }
    return r;
}

struct DecoObj { std::vector<std::string> tok; int ix = -1, iy = -1; float x = 0, y = 0; };
struct DecoVar { std::vector<DecoObj> objs; float minX = 1e9f, maxX = -1e9f, minY = 1e9f; int wCells = 1; };

static bool parseVar(std::string const& s, DecoVar& v) {
    for (auto& o : splitStr(s, ';')) {
        if (o.empty()) continue;
        DecoObj ob; ob.tok = splitStr(o, ',');
        for (size_t i = 0; i + 1 < ob.tok.size(); i += 2) {
            if (ob.tok[i] == "2") { ob.ix = (int)i + 1; ob.x = (float)std::atof(ob.tok[i + 1].c_str()); }
            if (ob.tok[i] == "3") { ob.iy = (int)i + 1; ob.y = (float)std::atof(ob.tok[i + 1].c_str()); }
        }
        if (ob.ix < 0 || ob.iy < 0) continue;
        v.minX = std::min(v.minX, ob.x); v.maxX = std::max(v.maxX, ob.x); v.minY = std::min(v.minY, ob.y);
        v.objs.push_back(std::move(ob));
    }
    if (v.objs.empty()) return false;
    v.wCells = std::max(1, (int)std::ceil((v.maxX - v.minX) / 30.f) + 1);
    return true;
}

static std::string getKV(std::vector<std::string> const& t, std::string const& k, std::string const& def) {
    for (size_t i = 0; i + 1 < t.size(); i += 2) if (t[i] == k) return t[i + 1];
    return def;
}
static void setKV(std::vector<std::string>& t, std::string const& k, std::string const& v) {
    for (size_t i = 0; i + 1 < t.size(); i += 2) if (t[i] == k) { t[i + 1] = v; return; }
    t.push_back(k); t.push_back(v);
}

struct NeonRGB { int r, g, b; };
static std::vector<NeonRGB> const& neonPalette(int style) {
    static std::vector<NeonRGB> dash = {{0,255,255},{255,60,220},{255,160,40},{170,90,255},{255,240,80},{120,255,255}};
    static std::vector<NeonRGB> fing = {{120,255,0},{0,255,120},{0,255,200},{60,255,60},{200,255,60},{20,170,50}};
    return style == 0 ? dash : fing;
}

static std::string f2(float v) { char b[48]; std::snprintf(b, sizeof b, "%.2f", v); return b; }
static std::string f3(float v) { char b[48]; std::snprintf(b, sizeof b, "%.3f", v); return b; }

// Semua object hasil mod ini dibuat NO TOUCH (121,1) supaya tidak mengganggu gameplay.
struct DecoBuilder {
    std::string s; int n = 0;

    void slab(float x, float y, float sx, float sy, int ch, int z) {
        s += "1," + std::to_string(NEON_SLAB_ID) + ",2," + f2(x) + ",3," + f2(y)
           + ",21," + std::to_string(g_neonBase + ch) + ",22," + std::to_string(g_neonBase + ch)
           + ",128," + f3(sx) + ",129," + f3(sy) + ",25," + std::to_string(z) + ",121,1;";
        n++;
    }
    void color(float x, float y, int ch, NeonRGB c, bool blend) {
        s += "1,899,2," + f2(x) + ",3," + f2(y) + ",36,1,7," + std::to_string(c.r) + ",8," + std::to_string(c.g)
           + ",9," + std::to_string(c.b) + ",10,0,35,1,23," + std::to_string(g_neonBase + ch)
           + (blend ? ",17,1" : "") + ";";
        n++;
    }
    void var(DecoVar const& v, float cx, float baseY, bool glow, std::map<std::string, int>& chmap) {
        float leftX = v.minX;   // object paling kiri contoh -> pusat sel (jaga posisi tetap di grid)
        for (auto const& o : v.objs) {
            auto t = o.tok;
            t[o.ix] = f2(cx + (o.x - leftX));
            t[o.iy] = f2(baseY + (o.y - v.minY));

            // paksa warna ke palet NEON (channel asli diganti)
            auto remap = [&](std::string const& orig) {
                if (!chmap.count(orig)) { int k = (int)chmap.size(); chmap[orig] = g_neonBase + CH_PAL + (k % 6); }
                return chmap[orig];
            };
            std::string c1 = getKV(t, "21", "0"), c2 = getKV(t, "22", c1);
            setKV(t, "21", std::to_string(remap(c1)));
            setKV(t, "22", std::to_string(remap(c2)));

            // halo glow: salinan lebih besar, additive, di belakang
            if (glow) {
                auto h = t;
                float sx = (float)std::atof(getKV(t, "128", getKV(t, "32", "1")).c_str());
                float sy = (float)std::atof(getKV(t, "129", getKV(t, "32", "1")).c_str());
                setKV(h, "128", f3(sx * 1.4f));
                setKV(h, "129", f3(sy * 1.4f));
                setKV(h, "21", std::to_string(g_neonBase + CH_GLOW));
                setKV(h, "22", std::to_string(g_neonBase + CH_GLOW));
                setKV(h, "25", "-5");
                setKV(h, "121", "1");
                s += joinStr(h, ',') + ";";
                n++;
            }
            s += joinStr(t, ',') + ";";
            n++;
        }
    }
};

// cells = sel kotak (gx, gy) yang terisi block. Sel (gx,gy) mencakup x [gx*30, gx*30+30), y [gy*30, gy*30+30);
// pusat object = gx*30+15, gy*30+15. minX/minY = posisi object block paling kiri / bawah.
static std::string buildDeco(std::set<std::pair<int,int>> const& cells, float minX, float minY,
                             std::vector<DecoVar> const& decos, std::vector<DecoVar> const& orbs,
                             DecoOpts const& o, int& count) {
    g_neonBase = 900 + o.style * 10;
    std::mt19937 rng(o.seed);
    auto chance = [&](float p) { return std::uniform_real_distribution<float>(0.f, 1.f)(rng) < p; };

    DecoBuilder b;
    float tx = std::max(minX - 45.f, 15.f);
    if (o.style == 0) {
        b.color(tx, minY, CH_EDGE, {0, 255, 255}, false);
        b.color(tx, minY, CH_GLOW, {190, 70, 255}, true);
    } else {
        b.color(tx, minY, CH_EDGE, {90, 255, 20}, false);
        b.color(tx, minY, CH_GLOW, {30, 255, 70}, true);
    }
    b.color(tx, minY, CH_WHITE, {255, 255, 255}, false);
    {
        auto const& pal = neonPalette(o.style);
        for (int i = 0; i < 6; i++) b.color(tx, minY, CH_PAL + i, pal[i], false);
    }
    std::map<std::string, int> chmap;
    std::map<int, int> nextFree, nextOrb;

    for (auto const& cell : cells) {
        int gx = cell.first, gy = cell.second;
        if (cells.count({gx, gy + 1})) continue;          // hanya sisi ATAS
        float cx = gx * 30.f + 15.f;
        float top = (gy + 1) * 30.f;                      // tepi atas block

        if (o.glow) {                                     // glow neon di atas block
            b.slab(cx, top + 12.f, 1.15f, 1.4f, CH_GLOW, -4);
            b.slab(cx, top + 6.f,  1.05f, 0.9f, CH_GLOW, -3);
            b.slab(cx, top + 2.6f, 1.0f,  0.34f, CH_EDGE, 1);
            b.slab(cx, top + 2.8f, 1.0f,  0.10f, CH_WHITE, 2);
        }
        if (!decos.empty() && (!nextFree.count(gy) || gx >= nextFree[gy])) {
            if (chance(0.7f)) {
                auto const& v = decos[rng() % decos.size()];
                b.var(v, cx, top + 15.f, o.glow, chmap);  // object paling bawah contoh -> sel tepat di atas block
                nextFree[gy] = gx + v.wCells;
            }
        }
        if (o.orb && !orbs.empty() && (!nextOrb.count(gy) || gx >= nextOrb[gy]) && chance(0.3f)) {
            auto const& v = orbs[rng() % orbs.size()];
            b.var(v, cx, top + 15.f + 60.f, o.glow, chmap);
            nextOrb[gy] = gx + v.wCells + 2;
        }
    }
    count = b.n;
    return b.s;
}
// ============================================================ END LOGIC

// ---------------------------------------------------------------- template storage
// kind 0 = deco, kind 1 = orb.  Satu variant = beberapa object dipisah ';'. Variant dipisah '~'.
static std::string tplKey(int style, int kind) { return "tpl-" + std::to_string(style) + "-" + std::to_string(kind); }

static std::vector<std::string> loadVariants(int style, int kind) {
    std::string raw = Mod::get()->getSavedValue<std::string>(tplKey(style, kind), std::string());
    std::vector<std::string> out;
    for (auto& v : splitStr(raw, '~')) if (!v.empty()) out.push_back(v);
    return out;
}
static void saveVariants(int style, int kind, std::vector<std::string> const& v) {
    Mod::get()->setSavedValue<std::string>(tplKey(style, kind), joinStr(v, '~'));
}

// ---------------------------------------------------------------- aksi di editor
static std::vector<GameObject*> selectedObjs(EditorUI* ui) {
    std::vector<GameObject*> r;
    if (auto sel = ui->getSelectedObjects()) {
        for (auto o : CCArrayExt<GameObject*>(sel)) r.push_back(o);
    }
    return r;
}

// return jumlah variant yang disimpan, 0 = tidak ada yang dipilih
static int saveSample(EditorUI* ui, int style, int kind) {
    auto objs = selectedObjs(ui);
    if (objs.empty()) return 0;
    std::string one;
    for (auto o : objs) {
        std::string t = std::string(o->getSaveString(ui->m_editorLayer));
        while (!t.empty() && t.back() == ';') t.pop_back();
        one += t + ";";
    }
    auto strs = loadVariants(style, kind);
    strs.push_back(one);
    if (strs.size() > 8) strs.erase(strs.begin());
    saveVariants(style, kind, strs);
    return (int)strs.size();
}

// return -1 = belum ada template, 0 = tidak ada block dipilih, >0 = jumlah object dibuat
static int applyDeco(EditorUI* ui, DecoOpts const& o) {
    auto lel = ui->m_editorLayer;
    auto objs = selectedObjs(ui);
    if (objs.empty()) return 0;

    std::vector<DecoVar> decos, orbs;
    for (auto& s : loadVariants(o.style, 0)) { DecoVar v; if (parseVar(s, v)) decos.push_back(v); }
    for (auto& s : loadVariants(o.style, 1)) { DecoVar v; if (parseVar(s, v)) orbs.push_back(v); }
    if (decos.empty()) return -1;

    std::set<std::pair<int,int>> cells;
    float minX = 1e9f, minY = 1e9f;
    for (auto ob : objs) {
        auto p = ob->getPosition();
        cells.insert({(int)std::floor(p.x / 30.f), (int)std::floor(p.y / 30.f)});
        minX = std::min(minX, p.x); minY = std::min(minY, p.y);
    }

    int cnt = 0;
    std::string str = buildDeco(cells, minX, minY, decos, orbs, o, cnt);

    auto created = lel->createObjectsFromString(str, true, true);
    if (created && created->count()) {
        lel->addToUndoList(UndoObject::createWithArray(created, UndoCommand::Paste), false);
        return (int)created->count();
    }
    return 0;
}

// ---------------------------------------------------------------- UI neon
static ccColor4F col4f(ccColor3B c, float a = 1.f) { return {c.r / 255.f, c.g / 255.f, c.b / 255.f, a}; }

static void neonRect(CCNode* parent, CCSize sz, ccColor3B col, int z) {
    auto d = CCDrawNode::create();
    CCPoint v[4] = {{0, 0}, {sz.width, 0}, {sz.width, sz.height}, {0, sz.height}};
    d->drawPolygon(v, 4, ccColor4F{0.02f, 0.01f, 0.06f, 0.96f}, 0.f, ccColor4F{0, 0, 0, 0});
    for (int i = 0; i < 6; i++) {
        float t = 7.f - i * 1.1f;
        d->drawPolygon(v, 4, ccColor4F{0, 0, 0, 0}, t, col4f(col, 0.07f + i * 0.05f));
    }
    d->drawPolygon(v, 4, ccColor4F{0, 0, 0, 0}, 1.3f, col4f(ccColor3B{255, 255, 255}, 0.9f));
    parent->addChild(d, z);
}

struct NeonBtn { CCNode* node = nullptr; CCScale9Sprite* ring = nullptr; CCLabelBMFont* label = nullptr; };

static NeonBtn makeNeonBtn(char const* text, ccColor3B col, CCSize sz, float scale = 0.55f) {
    CCPoint mid{sz.width / 2, sz.height / 2};
    auto node = CCNode::create();
    node->setContentSize(sz);
    auto ring = CCScale9Sprite::create("square02b_001.png");
    ring->setContentSize(sz); ring->setColor(col); ring->setPosition(mid);
    ring->runAction(CCRepeatForever::create(CCSequence::create(
        CCFadeTo::create(0.9f, 255), CCFadeTo::create(0.9f, 150), nullptr)));
    node->addChild(ring, 0);
    auto inner = CCScale9Sprite::create("square02b_001.png");
    inner->setContentSize(CCSize{sz.width - 5.f, sz.height - 5.f});
    inner->setColor(ccColor3B{10, 6, 24}); inner->setPosition(mid);
    node->addChild(inner, 1);
    auto lbl = CCLabelBMFont::create(text, "bigFont.fnt");
    lbl->setScale(scale); lbl->setColor(col);
    lbl->limitLabelWidth(sz.width - 14.f, scale, 0.2f);
    lbl->setPosition(mid);
    node->addChild(lbl, 2);
    return {node, ring, lbl};
}

class NeonPopup : public geode::Popup {
protected:
    EditorUI* m_ui = nullptr;
    DecoOpts m_o;
    NeonBtn m_dash, m_finger, m_glowB, m_orbB, m_rand;
    CCLabelBMFont* m_info = nullptr;

    static constexpr ccColor3B CYAN{0, 240, 255};
    static constexpr ccColor3B GREEN{70, 255, 60};
    static constexpr ccColor3B PINK{255, 60, 200};
    static constexpr ccColor3B YELLOW{255, 235, 60};
    static constexpr ccColor3B DIM{90, 90, 110};

    bool init(EditorUI* ui) {
        if (!Popup::init(330.f, 318.f)) return false;
        m_ui = ui;
        m_o.seed = std::random_device{}();
        if (m_bgSprite) m_bgSprite->setVisible(false);
        if (m_closeBtn) m_closeBtn->setVisible(false);

        // semua UI dibuat di root sendiri (tengah layar), tidak bergantung layout internal Popup
        CCSize sz{330.f, 318.f};
        auto win = CCDirector::sharedDirector()->getWinSize();
        auto root = CCNode::create();
        root->setContentSize(sz);
        root->setAnchorPoint(CCPoint{0.5f, 0.5f});
        root->setPosition(CCPoint{win.width / 2, win.height / 2});
        this->addChild(root, 10);

        neonRect(root, sz, CYAN, -5);

        auto title = CCLabelBMFont::create("NEON DECO", "goldFont.fnt");
        title->setColor(PINK); title->setScale(0.85f);
        title->setPosition(CCPoint{sz.width / 2, sz.height - 24.f});
        root->addChild(title);

        auto menu = CCMenu::create();
        menu->setPosition(CCPoint{0, 0});
        menu->setHandlerPriority(-510);
        root->addChild(menu);

        auto add = [menu](NeonBtn& b, CCPoint pos, auto cb) {
            auto it = CCMenuItemExt::createSpriteExtra(b.node, [cb](auto) mutable { cb(); });
            it->setPosition(pos);
            menu->addChild(it);
        };

        float mx = sz.width / 2, h = sz.height;
        m_dash   = makeNeonBtn("DASH", CYAN, CCSize{140, 38});
        m_finger = makeNeonBtn("FINGERDASH", GREEN, CCSize{140, 38});
        m_glowB  = makeNeonBtn("GLOW: ON", YELLOW, CCSize{140, 38});
        m_orbB   = makeNeonBtn("ORB: OFF", DIM, CCSize{140, 38});
        m_rand   = makeNeonBtn("ACAK", PINK, CCSize{292, 38});
        auto saveD = makeNeonBtn("SIMPAN DECO", CYAN, CCSize{140, 34}, 0.45f);
        auto saveO = makeNeonBtn("SIMPAN ORB", YELLOW, CCSize{140, 34}, 0.45f);
        auto clear = makeNeonBtn("HAPUS", ccColor3B{255, 80, 80}, CCSize{80, 28}, 0.45f);
        auto pilih = makeNeonBtn("PILIH", GREEN, CCSize{292, 46}, 0.8f);
        auto closeB = makeNeonBtn("X", PINK, CCSize{30, 30}, 0.6f);

        add(m_dash,   CCPoint{mx - 76, h - 64},  [this] { m_o.style = 0; refresh(); });
        add(m_finger, CCPoint{mx + 76, h - 64},  [this] { m_o.style = 1; refresh(); });
        add(m_glowB,  CCPoint{mx - 76, h - 108}, [this] { m_o.glow = !m_o.glow; refresh(); });
        add(m_orbB,   CCPoint{mx + 76, h - 108}, [this] { m_o.orb = !m_o.orb; refresh(); });
        add(m_rand,   CCPoint{mx, h - 152}, [this] {
            m_o.seed = std::random_device{}();
            m_rand.label->setString(("ACAK #" + std::to_string(m_o.seed % 1000)).c_str());
            m_rand.node->runAction(CCSequence::create(CCScaleTo::create(0.07f, 1.08f), CCScaleTo::create(0.07f, 1.f), nullptr));
        });
        add(saveD, CCPoint{mx - 76, h - 198}, [this] { onSave(0); });
        add(saveO, CCPoint{mx + 76, h - 198}, [this] { onSave(1); });
        add(clear, CCPoint{mx + 126, 82}, [this] {
            saveVariants(m_o.style, 0, {}); saveVariants(m_o.style, 1, {});
            Notification::create("Template style ini dihapus", NotificationIcon::Info)->show();
            refresh();
        });
        add(pilih, CCPoint{mx, 34}, [this] { onPilih(); });
        add(closeB, CCPoint{sz.width - 4.f, sz.height - 4.f}, [this] { this->keyBackClicked(); });

        m_info = CCLabelBMFont::create("", "chatFont.fnt");
        m_info->setScale(0.7f);
        m_info->setPosition(CCPoint{mx - 40, 82});
        root->addChild(m_info);

        refresh();
        return true;
    }

    void refresh() {
        auto setOn = [](NeonBtn& b, bool on, ccColor3B col) {
            b.ring->setColor(on ? col : ccColor3B{60, 60, 80});
            b.label->setColor(on ? col : ccColor3B{120, 120, 140});
        };
        setOn(m_dash,   m_o.style == 0, CYAN);
        setOn(m_finger, m_o.style == 1, GREEN);
        m_glowB.label->setString(m_o.glow ? "GLOW: ON" : "GLOW: OFF");
        m_orbB.label->setString(m_o.orb ? "ORB: ON" : "ORB: OFF");
        setOn(m_glowB, m_o.glow, YELLOW);
        setOn(m_orbB,  m_o.orb, CYAN);
        std::string info = std::string(m_o.style == 0 ? "Dash" : "Fingerdash") + ": "
            + std::to_string(loadVariants(m_o.style, 0).size()) + " deco, "
            + std::to_string(loadVariants(m_o.style, 1).size()) + " orb";
        m_info->setString(info.c_str());
    }

    void onSave(int kind) {
        int n = saveSample(m_ui, m_o.style, kind);
        if (n == 0) {
            Notification::create("Pilih contoh deco dulu!", NotificationIcon::Warning)->show();
            return;
        }
        Notification::create("Tersimpan (" + std::to_string(n) + " variant)", NotificationIcon::Success)->show();
        refresh();
    }

    void onPilih() {
        int n = applyDeco(m_ui, m_o);
        if (n == 0) {
            Notification::create("Pilih block dulu!", NotificationIcon::Warning)->show();
            return;
        }
        if (n < 0) {
            Notification::create("Simpan contoh deco dulu (SIMPAN DECO)", NotificationIcon::Warning)->show();
            return;
        }
        Notification::create("Deco terpasang (" + std::to_string(n) + " object)", NotificationIcon::Success)->show();
        this->keyBackClicked();
    }

public:
    static NeonPopup* create(EditorUI* ui) {
        auto ret = new NeonPopup();
        if (ret->init(ui)) { ret->autorelease(); return ret; }
        delete ret;
        return nullptr;
    }
};

// ---------------------------------------------------------------- tombol DECO di editor
class $modify(NeonEditorUI, EditorUI) {
    bool init(LevelEditorLayer* lel) {
        if (!EditorUI::init(lel)) return false;
        auto win = CCDirector::sharedDirector()->getWinSize();
        auto btn = makeNeonBtn("DECO", ccColor3B{255, 60, 200}, CCSize{78, 34}, 0.6f);
        EditorUI* self = this;
        auto item = CCMenuItemExt::createSpriteExtra(btn.node, [self](auto) {
            if (auto p = NeonPopup::create(self)) p->show();
        });
        auto menu = CCMenu::create();
        menu->addChild(item);
        menu->setPosition(CCPoint{win.width - 52.f, win.height - 62.f});
        menu->setID("neon-deco-menu"_spr);
        this->addChild(menu, 100);
        return true;
    }
};
