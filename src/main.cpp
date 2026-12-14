#include <Geode/Geode.hpp>
#include <Geode/modify/PauseLayer.hpp>
#include <Geode/modify/PlayLayer.hpp>
#include <Geode/modify/LevelEditorLayer.hpp>
#include <Geode/modify/EditorPauseLayer.hpp>
#include <Geode/modify/EditLevelLayer.hpp>
#include <Geode/modify/GJGarageLayer.hpp>
#include <Geode/modify/GameManager.hpp>
#include <algorithm>
#include <cctype>
#include <cmath>
#include <functional>
#include <string>

using namespace geode::prelude;

namespace {
bool g_nc = false, g_nv = false, g_ic = false;
CCPoint g_pNc{}, g_pWin{}, g_pCopy{}, g_pEd{}, g_pGar{};
bool g_hNc = false, g_hWin = false, g_hCopy = false, g_hEd = false, g_hGar = false;

void saveToggles() {
    auto* mod = Mod::get();
    if (!mod) return;
    mod->setSavedValue("noclip", g_nc);
    mod->setSavedValue("no_verify", g_nv);
    mod->setSavedValue("unlock_icons", g_ic);
}

void loadToggles() {
    auto* mod = Mod::get();
    if (!mod) return;
    g_nc = mod->getSavedValue<bool>("noclip", false);
    g_nv = mod->getSavedValue<bool>("no_verify", false);
    g_ic = mod->getSavedValue<bool>("unlock_icons", false);
}

void ensureLevelInLocalManager(GJGameLevel* lvl) {
    if (!lvl) return;
    lvl->m_levelType = GJLevelType::Editor;
    lvl->m_isEditable = true;
    if (g_nv) lvl->m_isVerified = true;

    if (auto* llm = LocalLevelManager::get(); llm && llm->m_localLevels) {
        if (!llm->m_localLevels->containsObject(lvl)) {
            llm->m_localLevels->insertObject(lvl, 0);
        }
        int maxId = 0;
        for (unsigned int i = 0; i < llm->m_localLevels->count(); ++i) {
            if (auto* other = dynamic_cast<GJGameLevel*>(llm->m_localLevels->objectAtIndex(i))) {
                if (other->m_localID > maxId) maxId = other->m_localID;
            }
        }
        if (lvl->m_localID <= 0) {
            lvl->m_localID = maxId + 1;
        }
    }
}

void flushSave() {
    if (auto* gm = GameManager::get()) {
        gm->saveGame();
    }
}

CCPoint clampP(CCPoint p, CCNode* n, float rad = 26.f) {
    auto ws = CCDirector::get()->getWinSize();
    float r = rad;
    if (n) {
        auto sz = n->getContentSize();
        float m = std::max(sz.width * std::abs(n->getScaleX()), sz.height * std::abs(n->getScaleY()));
        if (m > 1.f) r = m * 0.5f;
    }
    r = std::min(r, std::min(ws.width, ws.height) * 0.4f);
    float x0 = r + 4.f, x1 = std::max(x0, ws.width - r - 4.f);
    float y0 = r + 4.f, y1 = std::max(y0, ws.height - r - 4.f);
    return { std::clamp(p.x, x0, x1), std::clamp(p.y, y0, y1) };
}

CCNode* circle(const std::string& t, ccColor3B bg, ccColor3B fg, float r = 25.f) {
    auto* c = CCNode::create();
    float d = r * 2.f;
    c->setContentSize({ d, d });
    c->setAnchorPoint({ 0.5f, 0.5f });
    if (auto* dn = CCDrawNode::create()) {
        dn->drawCircle({ r, r }, r, { bg.r / 255.f, bg.g / 255.f, bg.b / 255.f, 0.92f }, 1.5f, { 1.f, 1.f, 1.f, 0.85f }, 24);
        c->addChild(dn, 1);
    }
    if (auto* l = CCLabelBMFont::create(t.c_str(), "bigFont.fnt")) {
        l->setColor(fg);
        l->setPosition({ r, r });
        float w = l->getContentSize().width;
        l->setScale(w > 0.f ? std::min(0.28f, (d * 0.82f) / w) : 0.28f);
        c->addChild(l, 2);
    }
    return c;
}

class DragOne : public CCLayer {
public:
    CCMenu* m_m = nullptr; CCNode* m_ref = nullptr; CCPoint* m_p = nullptr; bool* m_h = nullptr;
    float m_r = 25.f; bool m_tr = false, m_dg = false; CCPoint m_t0{}, m_p0{};
    static DragOne* create(CCMenu* m, CCNode* ref, CCPoint* p, bool* h, float r = 25.f) {
        auto* o = new DragOne();
        if (o && o->init()) { o->autorelease(); o->m_m = m; o->m_ref = ref; o->m_p = p; o->m_h = h; o->m_r = r; o->setTouchEnabled(true); return o; }
        CC_SAFE_DELETE(o); return nullptr;
    }
    void registerWithTouchDispatcher() override { CCTouchDispatcher::get()->addTargetedDelegate(this, -600, false); }
    void onExit() override { CCTouchDispatcher::get()->removeDelegate(this); CCLayer::onExit(); }
    bool hit(CCTouch* t) {
        if (!m_m || !m_m->isVisible()) return false;
        auto lp = m_m->convertToNodeSpace(t->getLocation());
        float hr = m_r * 1.15f;
        return std::abs(lp.x) <= hr && std::abs(lp.y) <= hr;
    }
    bool ccTouchBegan(CCTouch* t, CCEvent*) override {
        if (!hit(t)) return false;
        m_tr = true; m_dg = false; m_t0 = t->getLocation(); m_p0 = m_m->getPosition(); return true;
    }
    void ccTouchMoved(CCTouch* t, CCEvent*) override {
        if (!m_tr || !m_m) return;
        auto c = t->getLocation(); CCPoint d{ c.x - m_t0.x, c.y - m_t0.y };
        if (std::hypot(d.x, d.y) > 10.f) m_dg = true;
        if (m_dg) {
            auto cl = clampP({ m_p0.x + d.x, m_p0.y + d.y }, m_ref ? m_ref : m_m, m_r);
            m_m->setPosition(cl); if (m_p) *m_p = cl; if (m_h) *m_h = true;
        }
    }
    void ccTouchEnded(CCTouch*, CCEvent*) override { m_tr = m_dg = false; }
    void ccTouchCancelled(CCTouch*, CCEvent*) override { m_tr = m_dg = false; }
};

void forceEnableAllMenuItems(CCNode* node) {
    if (!node) return;
    if (auto* item = dynamic_cast<CCMenuItem*>(node)) {
        item->setEnabled(true);
        if (auto* rgba = dynamic_cast<CCRGBAProtocol*>(item)) {
            rgba->setOpacity(255);
        }
    }
    if (node->getChildren()) {
        for (unsigned int i = 0; i < node->getChildrenCount(); ++i) {
            if (auto* ch = dynamic_cast<CCNode*>(node->getChildren()->objectAtIndex(i))) {
                forceEnableAllMenuItems(ch);
            }
        }
    }
}

void makeLevelWritable(LevelEditorLayer* editor) {
    if (!editor) return;
    ensureLevelInLocalManager(editor->m_level);
}

GJGameLevel* createEditableClone(GJGameLevel* src, const std::string& suffix = " (Copy)") {
    if (!src) return nullptr;
    auto* copy = GJGameLevel::create();
    if (!copy) return nullptr;

    std::string nameStr = src->m_levelName;
    std::string creatorStr = src->m_creatorName;
    std::string descStr = src->m_levelDesc;
    std::string dataStr = src->m_levelString;

    copy->m_levelName = nameStr + suffix;
    copy->m_creatorName = creatorStr;
    copy->m_levelDesc = descStr;
    copy->m_levelString = dataStr;
    copy->m_audioTrack = src->m_audioTrack;
    copy->m_songID = src->m_songID;
    copy->m_levelLength = src->m_levelLength;
    copy->m_difficulty = src->m_difficulty;
    copy->m_stars = src->m_stars;
    copy->m_coins = src->m_coins;
    copy->m_levelType = GJLevelType::Editor;
    copy->m_isEditable = true;
    copy->m_isVerified = g_nv ? true : false;

    ensureLevelInLocalManager(copy);
    flushSave();
    return copy;
}
}

$on_mod(Loaded) {
    loadToggles();
}

class $modify(ModEditorPause, EditorPauseLayer) {
    void unlockAll(LevelEditorLayer* editor = nullptr) {
        makeLevelWritable(editor ? editor : this->m_editorLayer);
        forceEnableAllMenuItems(this);
    }
    bool init(LevelEditorLayer* editor) {
        if (!EditorPauseLayer::init(editor)) return false;
        unlockAll(editor);
        return true;
    }
    void customSetup() {
        EditorPauseLayer::customSetup();
        unlockAll(this->m_editorLayer);
    }
    void onSave(CCObject* sender) {
        unlockAll(this->m_editorLayer);
        EditorPauseLayer::onSave(sender);
        unlockAll(this->m_editorLayer);
        flushSave();
    }
    void onSaveAndPlay(CCObject* sender) {
        unlockAll(this->m_editorLayer);
        EditorPauseLayer::onSaveAndPlay(sender);
        flushSave();
    }
    void onSaveAndExit(CCObject* sender) {
        unlockAll(this->m_editorLayer);
        EditorPauseLayer::onSaveAndExit(sender);
        flushSave();
    }
};

class $modify(ModPlay, PlayLayer) {
    void levelComplete() {
        auto* lvl = this->m_level;
        bool wasEditable = false;
        GJLevelType prevType = GJLevelType::Saved;

        if (lvl && (lvl->m_isEditable || lvl->m_levelType == GJLevelType::Editor)) {
            wasEditable = lvl->m_isEditable;
            prevType = lvl->m_levelType;
            lvl->m_isEditable = false;
            lvl->m_levelType = GJLevelType::Saved;
        }

        PlayLayer::levelComplete();

        if (lvl && wasEditable) {
            lvl->m_isEditable = true;
            lvl->m_levelType = prevType;
            flushSave();
        }
    }

    void destroyPlayer(PlayerObject* p, GameObject* o) {
        if (!g_nc) PlayLayer::destroyPlayer(p, o);
    }
};

class $modify(ModPause, PauseLayer) {
    struct Fields { bool open = false; CCNode* panel = nullptr; };

    void goEditor() {
        auto* pl = GameManager::get()->getPlayLayer();
        if (!pl || !pl->m_level) return;

        GJGameLevel* target = pl->m_level;
        if (target->m_levelType != GJLevelType::Editor || !target->m_isEditable) {
            if (auto* cloned = createEditableClone(target, " (Edit)")) {
                target = cloned;
            }
        }
        ensureLevelInLocalManager(target);
        flushSave();

        if (auto* sc = LevelEditorLayer::scene(target, false)) {
            CCDirector::get()->replaceScene(CCTransitionFade::create(0.5f, sc));
        }
    }

    void copyCurrentLevelToMyLevels() {
        auto* pl = GameManager::get()->getPlayLayer();
        if (!pl || !pl->m_level) return;

        createEditableClone(pl->m_level, " (Copy)");
        if (auto* l = CCLabelBMFont::create("Copied!", "bigFont.fnt")) {
            auto ws = CCDirector::get()->getWinSize();
            l->setPosition({ ws.width * 0.5f, ws.height * 0.85f });
            l->setScale(0.5f);
            l->setColor({ 130, 255, 160 });
            this->addChild(l, 50);
            l->runAction(CCSequence::create(CCDelayTime::create(1.0f), CCFadeOut::create(0.3f), CCRemoveSelf::create(), nullptr));
        }
    }

    void addEdBtn() {
        auto* pl = GameManager::get()->getPlayLayer();
        if (!pl || !pl->m_level) return;

        CCNode* vis = CCSprite::createWithSpriteFrameName("GJ_editBtn_001.png");
        if (!vis) vis = circle("Edit", { 50, 155, 65 }, { 200, 255, 210 }, 24.f);
        if (!vis) return;

        auto* btn = CCMenuItemExt::createSpriteExtra(vis, [this](CCMenuItemSpriteExtra*) { goEditor(); });
        if (!btn) return;
        btn->setID("always-level-editor-btn");
        btn->setScale(0.72f);

        auto ws = CCDirector::get()->getWinSize();
        auto* fm = CCMenu::create();
        fm->setID("always-level-editor-menu");
        fm->setPosition(clampP({ ws.width * 0.14f, ws.height * 0.78f }, vis, 24.f));
        btn->setPosition({});
        fm->addChild(btn);
        this->addChild(fm, 34);
    }

    void runAfterResume(const std::function<void(PlayLayer*)>& fn) {
        auto* pl = GameManager::get()->getPlayLayer();
        this->onResume(nullptr);
        if (fn) fn(pl);
    }

    void addBtn(const std::string& id, const std::string& tx, ccColor3B bg, ccColor3B fg,
                CCPoint dp, CCPoint* sp, bool* hp, float r, const std::function<void(CCMenuItemSpriteExtra*)>& cb) {
        if (!m_fields->panel) return;
        auto* vis = circle(tx, bg, fg, r); if (!vis) return;
        auto* btn = CCMenuItemExt::createSpriteExtra(vis, cb); if (!btn) return;
        btn->setID(id); btn->setPosition({});
        auto* m = CCMenu::create(); m->setID(id + "-menu"); m->addChild(btn);
        auto cl = clampP((hp && *hp) ? *sp : dp, vis, r);
        m->setPosition(cl); if (sp) *sp = cl; if (hp) *hp = true;
        m_fields->panel->addChild(m, 35);
        if (auto* d = DragOne::create(m, vis, sp, hp, r)) m_fields->panel->addChild(d, 36);
    }

    void rebuild() {
        if (!m_fields->panel) return;
        m_fields->panel->removeAllChildren();
        m_fields->panel->setVisible(m_fields->open);
        if (!m_fields->open) return;
        auto ws = CCDirector::get()->getWinSize(); float r = 24.f;
        addBtn("nc-btn", g_nc ? "Noclip\nON" : "Noclip\nOFF", g_nc ? ccColor3B{35,130,55} : ccColor3B{130,40,40},
               g_nc ? ccColor3B{130,255,160} : ccColor3B{255,140,140}, {ws.width*0.62f, ws.height*0.66f}, &g_pNc, &g_hNc, r,
               [this](CCMenuItemSpriteExtra*) { g_nc = !g_nc; saveToggles(); rebuild(); });
        addBtn("win-btn", "Win", {35,105,155}, {150,230,255}, {ws.width*0.74f, ws.height*0.66f}, &g_pWin, &g_hWin, r,
               [this](CCMenuItemSpriteExtra*) { runAfterResume([](PlayLayer* pl) { if (pl) pl->levelComplete(); }); });
        addBtn("copy-btn", "Copy", {120,75,165}, {235,200,255}, {ws.width*0.86f, ws.height*0.66f}, &g_pCopy, &g_hCopy, r,
               [this](CCMenuItemSpriteExtra*) { copyCurrentLevelToMyLevels(); });
    }

    void customSetup() {
        PauseLayer::customSetup(); addEdBtn();
        auto ws = CCDirector::get()->getWinSize();
        auto* spr = CCSprite::createWithSpriteFrameName("GJ_optionsBtn_001.png");
        if (!spr) spr = CCSprite::create("GJ_button_01.png");
        if (spr) {
            spr->setScale(0.75f);
            if (auto* btn = CCMenuItemExt::createSpriteExtra(spr, [this](CCMenuItemSpriteExtra*) { m_fields->open = !m_fields->open; rebuild(); })) {
                btn->setID("pause-mod-settings-btn");
                auto* fm = CCMenu::create(); fm->setID("pause-mod-settings-menu");
                fm->setPosition(clampP({ws.width*0.88f, ws.height*0.82f}, spr, 24.f));
                fm->addChild(btn); this->addChild(fm, 34);
            }
        }
        auto* p = CCNode::create(); p->setID("pause-mod-panel"); p->setVisible(false);
        this->addChild(p, 35); m_fields->panel = p;
    }
};

class $modify(ModEdit, EditLevelLayer) {
    struct Fields { CCMenu* m = nullptr; };
    void rebuildEd() {
        if (!m_fields->m) return; m_fields->m->removeAllChildren(); float r = 26.f;
        auto* vis = circle(g_nv ? "NoVer\nON" : "NoVer\nOFF", g_nv ? ccColor3B{35,130,55} : ccColor3B{130,40,40},
                           g_nv ? ccColor3B{130,255,160} : ccColor3B{255,140,140}, r);
        if (!vis) return;
        auto* btn = CCMenuItemExt::createSpriteExtra(vis, [this](CCMenuItemSpriteExtra*) {
            g_nv = !g_nv; saveToggles();
            if (this->m_level && g_nv) this->m_level->m_isVerified = true;
            rebuildEd();
        });
        if (!btn) return;
        btn->setID("no-verify-circle-btn"); btn->setPosition({}); m_fields->m->addChild(btn);
        auto cl = clampP(m_fields->m->getPosition(), vis, r);
        m_fields->m->setPosition(cl); g_pEd = cl; g_hEd = true;
    }
    bool init(GJGameLevel* l) {
        if (!EditLevelLayer::init(l)) return false;
        if (this->m_level && g_nv) this->m_level->m_isVerified = true;
        auto ws = CCDirector::get()->getWinSize();
        auto* m = CCMenu::create(); m->setID("edit-noverify-circle-menu");
        m->setPosition(g_hEd ? g_pEd : CCPoint{ws.width*0.85f, ws.height*0.25f});
        this->addChild(m, 30); m_fields->m = m; rebuildEd();
        if (auto* d = DragOne::create(m, m, &g_pEd, &g_hEd, 26.f)) this->addChild(d, 31);
        return true;
    }
};

class $modify(ModGM, GameManager) {
    bool isIconUnlocked(int id, IconType t) { return g_ic ? true : GameManager::isIconUnlocked(id, t); }
    bool isColorUnlocked(int id, UnlockType t) { return g_ic ? true : GameManager::isColorUnlocked(id, t); }
};

class $modify(ModGarage, GJGarageLayer) {
    struct Fields { CCMenu* m = nullptr; };
    void rebuildGar() {
        if (!m_fields->m) return; m_fields->m->removeAllChildren(); float r = 26.f;
        auto* vis = circle(g_ic ? "Icons\nON" : "Icons\nOFF", g_ic ? ccColor3B{35,130,55} : ccColor3B{130,40,40},
                           g_ic ? ccColor3B{130,255,160} : ccColor3B{255,140,140}, r);
        if (!vis) return;
        auto* btn = CCMenuItemExt::createSpriteExtra(vis, [this](CCMenuItemSpriteExtra*) { g_ic = !g_ic; saveToggles(); rebuildGar(); });
        if (!btn) return;
        btn->setID("all-icons-circle-btn"); btn->setPosition({}); m_fields->m->addChild(btn);
        auto cl = clampP(m_fields->m->getPosition(), vis, r);
        m_fields->m->setPosition(cl); g_pGar = cl; g_hGar = true;
    }
    bool init() {
        if (!GJGarageLayer::init()) return false;
        auto ws = CCDirector::get()->getWinSize();
        auto* m = CCMenu::create(); m->setID("garage-unlock-circle-menu");
        m->setPosition(g_hGar ? g_pGar : CCPoint{ws.width*0.85f, ws.height*0.85f});
        this->addChild(m, 30); m_fields->m = m; rebuildGar();
        if (auto* d = DragOne::create(m, m, &g_pGar, &g_hGar, 26.f)) this->addChild(d, 31);
        return true;
    }
};
