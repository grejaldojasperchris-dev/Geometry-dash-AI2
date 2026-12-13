#include <Geode/Geode.hpp>
#include <Geode/modify/PauseLayer.hpp>
#include <Geode/modify/PlayLayer.hpp>
#include <Geode/modify/LevelEditorLayer.hpp>
#include <Geode/modify/EditLevelLayer.hpp>
#include <Geode/modify/GJGarageLayer.hpp>
#include <Geode/modify/GameManager.hpp>
#include <algorithm>
#include <cmath>
#include <functional>
#include <string>

using namespace geode::prelude;

namespace {
bool g_noclip = false, g_coins = false, g_noVerify = false, g_allIcons = false;
CCPoint g_noclipPos{}, g_winPos{}, g_coinsPos{}, g_editPos{}, g_garagePos{};
bool g_hasNoclipPos = false, g_hasWinPos = false, g_hasCoinsPos = false, g_hasEditPos = false, g_hasGaragePos = false;

CCPoint clampPos(CCPoint p, CCNode* n, float rad = 26.f) {
    auto ws = CCDirector::get()->getWinSize();
    float r = rad;
    if (n) {
        auto sz = n->getContentSize();
        float m = std::max(sz.width * std::abs(n->getScaleX()), sz.height * std::abs(n->getScaleY()));
        if (m > 1.f) r = m * 0.5f;
    }
    r = std::min(r, std::min(ws.width, ws.height) * 0.4f);
    float minX = r + 4.f, maxX = std::max(minX, ws.width - r - 4.f);
    float minY = r + 4.f, maxY = std::max(minY, ws.height - r - 4.f);
    return { std::clamp(p.x, minX, maxX), std::clamp(p.y, minY, maxY) };
}

CCNode* makeCircle(const std::string& txt, ccColor3B bg, ccColor3B fg, float r = 25.f) {
    auto* c = CCNode::create();
    float d = r * 2.f;
    c->setContentSize({ d, d });
    c->setAnchorPoint({ 0.5f, 0.5f });
    if (auto* dn = CCDrawNode::create()) {
        dn->drawCircle({ r, r }, r, { bg.r / 255.f, bg.g / 255.f, bg.b / 255.f, 0.92f }, 1.5f, { 1.f, 1.f, 1.f, 0.85f }, 24);
        dn->setPosition({ 0.f, 0.f });
        c->addChild(dn, 1);
    }
    if (auto* lbl = CCLabelBMFont::create(txt.c_str(), "bigFont.fnt")) {
        lbl->setColor(fg);
        lbl->setPosition({ r, r });
        float w = lbl->getContentSize().width;
        lbl->setScale(w > 0.f ? std::min(0.28f, (d * 0.82f) / w) : 0.28f);
        c->addChild(lbl, 2);
    }
    return c;
}

class DragCtrl : public CCLayer {
public:
    CCMenu* m_menu = nullptr;
    CCNode* m_ref = nullptr;
    CCPoint* m_pos = nullptr;
    bool* m_has = nullptr;
    float m_r = 25.f;
    bool m_track = false, m_drag = false;
    CCPoint m_t0{}, m_p0{};

    static DragCtrl* create(CCMenu* m, CCNode* ref, CCPoint* pos, bool* has, float r = 25.f) {
        auto* ret = new DragCtrl();
        if (ret && ret->init()) {
            ret->autorelease();
            ret->m_menu = m; ret->m_ref = ref; ret->m_pos = pos; ret->m_has = has; ret->m_r = r;
            ret->setTouchEnabled(true);
            return ret;
        }
        CC_SAFE_DELETE(ret);
        return nullptr;
    }
    void registerWithTouchDispatcher() override { CCTouchDispatcher::get()->addTargetedDelegate(this, -600, false); }
    void onExit() override { CCTouchDispatcher::get()->removeDelegate(this); CCLayer::onExit(); }
    bool hit(CCTouch* t) {
        if (!m_menu || !m_menu->isVisible()) return false;
        auto lp = m_menu->convertToNodeSpace(t->getLocation());
        float hr = m_r * 1.15f;
        return std::abs(lp.x) <= hr && std::abs(lp.y) <= hr;
    }
    bool ccTouchBegan(CCTouch* t, CCEvent*) override {
        if (!hit(t)) return false;
        m_track = true; m_drag = false; m_t0 = t->getLocation(); m_p0 = m_menu->getPosition();
        return true;
    }
    void ccTouchMoved(CCTouch* t, CCEvent*) override {
        if (!m_track || !m_menu) return;
        auto c = t->getLocation();
        CCPoint d{ c.x - m_t0.x, c.y - m_t0.y };
        if (std::hypot(d.x, d.y) > 10.f) m_drag = true;
        if (m_drag) {
            auto cl = clampPos({ m_p0.x + d.x, m_p0.y + d.y }, m_ref ? m_ref : m_menu, m_r);
            m_menu->setPosition(cl);
            if (m_pos) *m_pos = cl;
            if (m_has) *m_has = true;
        }
    }
    void ccTouchEnded(CCTouch*, CCEvent*) override { m_track = m_drag = false; }
    void ccTouchCancelled(CCTouch*, CCEvent*) override { m_track = m_drag = false; }
};
}

class $modify(ModPlayLayer, PlayLayer) {
    void collectCoins(float dt = 0.016f) {
        if (!this->m_objects) return;
        auto pp = this->m_player1 ? this->m_player1->getPosition() : CCPoint{};
        for (unsigned int i = 0; i < this->m_objects->count(); ++i) {
            auto* obj = dynamic_cast<GameObject*>(this->m_objects->objectAtIndex(i));
            if (!obj) continue;
            if (obj->m_objectType == GameObjectType::UserCoin || obj->m_objectType == GameObjectType::SecretCoin) {
                if (obj->isVisible() && !obj->m_hasBeenPickedUp) {
                    if (this->m_player1) {
                        obj->setPosition(pp);
                        this->collidedWithObject(this->m_player1, obj, nullptr, 0);
                    }
                    if (!obj->m_hasBeenPickedUp) {
                        this->destroySpecial(obj);
                    }
                }
            }
        }
        if (this->m_player1) {
            this->checkCollisions(this->m_player1, dt);
        }
    }
    void destroyPlayer(PlayerObject* p, GameObject* o) {
        if (g_noclip) return;
        PlayLayer::destroyPlayer(p, o);
    }
    void levelComplete() {
        if (g_coins) this->collectCoins(0.016f);
        PlayLayer::levelComplete();
    }
    void update(float dt) {
        PlayLayer::update(dt);
        if (g_coins && this->m_player1 && this->m_objects) this->collectCoins(dt);
    }
};

class $modify(ModPauseLayer, PauseLayer) {
    struct Fields { bool m_open = false; CCNode* m_panel = nullptr; };

    void openEditor() {
        if (auto* pl = GameManager::get()->getPlayLayer()) {
            if (pl->m_level) {
                if (auto* sc = LevelEditorLayer::scene(pl->m_level, false)) {
                    CCDirector::get()->replaceScene(CCTransitionFade::create(0.5f, sc));
                }
            }
        }
    }
    void onEdit(CCObject* s) {
        if (auto* pl = GameManager::get()->getPlayLayer(); pl && pl->m_level) { openEditor(); return; }
        PauseLayer::onEdit(s);
    }
    void addEditorBtn() {
        auto* pl = GameManager::get()->getPlayLayer();
        if (!pl || !pl->m_level) return;

        auto* spr = CCSprite::createWithSpriteFrameName("GJ_editBtn_001.png");
        if (!spr) spr = makeCircle("Edit", { 50, 155, 65 }, { 200, 255, 210 }, 26.f);
        if (!spr) return;

        auto* btn = CCMenuItemExt::createSpriteExtra(spr, [this](CCMenuItemSpriteExtra*) { this->openEditor(); });
        if (!btn) return;
        btn->setID("always-level-editor-btn");

        if (auto* actionsMenu = typeinfo_cast<CCMenu*>(this->getChildByID("actions-menu"))) {
            float minX = 0.f;
            float targetY = 0.f;
            bool hasChild = false;
            if (actionsMenu->getChildren()) {
                for (unsigned int i = 0; i < actionsMenu->getChildrenCount(); ++i) {
                    if (auto* ch = dynamic_cast<CCNode*>(actionsMenu->getChildren()->objectAtIndex(i))) {
                        auto p = ch->getPosition();
                        if (!hasChild || p.x < minX) {
                            minX = p.x;
                            targetY = p.y;
                            hasChild = true;
                        }
                    }
                }
            }
            btn->setPosition(hasChild ? CCPoint{ minX - 64.f, targetY } : CCPoint{ -160.f, 0.f });
            actionsMenu->addChild(btn);
            actionsMenu->updateLayout();
            return;
        }

        auto ws = CCDirector::get()->getWinSize();
        auto* fm = CCMenu::create();
        fm->setID("always-level-editor-menu");
        fm->setPosition({ ws.width * 0.22f, ws.height * 0.50f });
        btn->setPosition({});
        fm->addChild(btn);
        this->addChild(fm, 34);
    }
    void closeAndRun(const std::function<void(PlayLayer*)>& fn) {
        auto* pl = GameManager::get()->getPlayLayer();
        this->onResume(nullptr);
        if (fn) fn(pl);
    }
    void addCircleBtn(CCNode* par, const std::string& id, const std::string& txt, ccColor3B bg, ccColor3B fg,
                      CCPoint defPos, CCPoint* sp, bool* hp, float r, const std::function<void(CCMenuItemSpriteExtra*)>& cb) {
        if (!par) return;
        auto* vis = makeCircle(txt, bg, fg, r);
        if (!vis) return;
        auto* btn = CCMenuItemExt::createSpriteExtra(vis, cb);
        if (!btn) return;
        btn->setID(id); btn->setPosition({});
        auto* menu = CCMenu::create();
        menu->setID(id + "-menu");
        menu->addChild(btn);
        auto cl = clampPos((hp && *hp) ? *sp : defPos, vis, r);
        menu->setPosition(cl);
        if (sp) *sp = cl;
        if (hp) *hp = true;
        par->addChild(menu, 35);
        if (auto* d = DragCtrl::create(menu, vis, sp, hp, r)) par->addChild(d, 36);
    }
    void rebuildPanel() {
        if (!m_fields->m_panel) return;
        m_fields->m_panel->removeAllChildren();
        m_fields->m_panel->setVisible(m_fields->m_open);
        if (!m_fields->m_open) return;
        auto ws = CCDirector::get()->getWinSize();
        float r = 24.f;
        addCircleBtn(m_fields->m_panel, "noclip-circle-btn", g_noclip ? "Noclip\nON" : "Noclip\nOFF",
                     g_noclip ? ccColor3B{ 35, 130, 55 } : ccColor3B{ 130, 40, 40 },
                     g_noclip ? ccColor3B{ 130, 255, 160 } : ccColor3B{ 255, 140, 140 },
                     { ws.width * 0.62f, ws.height * 0.66f }, &g_noclipPos, &g_hasNoclipPos, r,
                     [this](CCMenuItemSpriteExtra*) { g_noclip = !g_noclip; this->rebuildPanel(); });
        addCircleBtn(m_fields->m_panel, "win-circle-btn", "Win",
                     { 35, 105, 155 }, { 150, 230, 255 },
                     { ws.width * 0.74f, ws.height * 0.66f }, &g_winPos, &g_hasWinPos, r,
                     [this](CCMenuItemSpriteExtra*) { this->closeAndRun([](PlayLayer* pl) { if (pl) pl->levelComplete(); }); });
        addCircleBtn(m_fields->m_panel, "coins-circle-btn", g_coins ? "Coins\nON" : "Coins\nOFF",
                     g_coins ? ccColor3B{ 135, 115, 25 } : ccColor3B{ 95, 50, 50 },
                     g_coins ? ccColor3B{ 255, 235, 120 } : ccColor3B{ 255, 155, 155 },
                     { ws.width * 0.86f, ws.height * 0.66f }, &g_coinsPos, &g_hasCoinsPos, r,
                     [this](CCMenuItemSpriteExtra*) { g_coins = !g_coins; this->rebuildPanel(); });
    }
    void customSetup() {
        PauseLayer::customSetup();
        addEditorBtn();
        auto ws = CCDirector::get()->getWinSize();
        auto* spr = CCSprite::createWithSpriteFrameName("GJ_optionsBtn_001.png");
        if (!spr) spr = CCSprite::create("GJ_button_01.png");
        if (spr) {
            spr->setScale(0.75f);
            if (auto* btn = CCMenuItemExt::createSpriteExtra(spr, [this](CCMenuItemSpriteExtra*) {
                m_fields->m_open = !m_fields->m_open; this->rebuildPanel();
            })) {
                btn->setID("pause-mod-settings-btn");
                auto* fm = CCMenu::create();
                fm->setID("pause-mod-settings-menu");
                fm->setPosition(clampPos({ ws.width * 0.88f, ws.height * 0.82f }, spr, 24.f));
                fm->addChild(btn);
                this->addChild(fm, 34);
            }
        }
        auto* p = CCNode::create();
        p->setID("pause-mod-panel");
        p->setVisible(false);
        this->addChild(p, 35);
        m_fields->m_panel = p;
    }
};

class $modify(NoVerifyEditLevelLayer, EditLevelLayer) {
    struct Fields { CCMenu* m_menu = nullptr; };
    void rebuildEdit() {
        if (!m_fields->m_menu) return;
        m_fields->m_menu->removeAllChildren();
        float r = 26.f;
        auto* vis = makeCircle(g_noVerify ? "NoVer\nON" : "NoVer\nOFF",
                               g_noVerify ? ccColor3B{ 35, 130, 55 } : ccColor3B{ 130, 40, 40 },
                               g_noVerify ? ccColor3B{ 130, 255, 160 } : ccColor3B{ 255, 140, 140 }, r);
        if (!vis) return;
        auto* btn = CCMenuItemExt::createSpriteExtra(vis, [this](CCMenuItemSpriteExtra*) {
            g_noVerify = !g_noVerify;
            if (this->m_level && g_noVerify) this->m_level->m_isVerified = true;
            this->rebuildEdit();
        });
        if (!btn) return;
        btn->setID("no-verify-circle-btn"); btn->setPosition({});
        m_fields->m_menu->addChild(btn);
        auto cl = clampPos(m_fields->m_menu->getPosition(), vis, r);
        m_fields->m_menu->setPosition(cl);
        g_editPos = cl; g_hasEditPos = true;
    }
    bool init(GJGameLevel* lvl) {
        if (!EditLevelLayer::init(lvl)) return false;
        if (this->m_level && g_noVerify) this->m_level->m_isVerified = true;
        auto ws = CCDirector::get()->getWinSize();
        auto* m = CCMenu::create();
        m->setID("edit-noverify-circle-menu");
        m->setPosition(g_hasEditPos ? g_editPos : CCPoint{ ws.width * 0.85f, ws.height * 0.25f });
        this->addChild(m, 30);
        m_fields->m_menu = m;
        rebuildEdit();
        if (auto* d = DragCtrl::create(m, m, &g_editPos, &g_hasEditPos, 26.f)) this->addChild(d, 31);
        return true;
    }
};

class $modify(UnlockIconsGameManager, GameManager) {
    bool isIconUnlocked(int id, IconType t) { return g_allIcons ? true : GameManager::isIconUnlocked(id, t); }
    bool isColorUnlocked(int id, UnlockType t) { return g_allIcons ? true : GameManager::isColorUnlocked(id, t); }
};

class $modify(UnlockIconsGarageLayer, GJGarageLayer) {
    struct Fields { CCMenu* m_menu = nullptr; };
    void rebuildGarage() {
        if (!m_fields->m_menu) return;
        m_fields->m_menu->removeAllChildren();
        float r = 26.f;
        auto* vis = makeCircle(g_allIcons ? "Icons\nON" : "Icons\nOFF",
                               g_allIcons ? ccColor3B{ 35, 130, 55 } : ccColor3B{ 130, 40, 40 },
                               g_allIcons ? ccColor3B{ 130, 255, 160 } : ccColor3B{ 255, 140, 140 }, r);
        if (!vis) return;
        auto* btn = CCMenuItemExt::createSpriteExtra(vis, [this](CCMenuItemSpriteExtra*) {
            g_allIcons = !g_allIcons;
            this->rebuildGarage();
        });
        if (!btn) return;
        btn->setID("all-icons-circle-btn"); btn->setPosition({});
        m_fields->m_menu->addChild(btn);
        auto cl = clampPos(m_fields->m_menu->getPosition(), vis, r);
        m_fields->m_menu->setPosition(cl);
        g_garagePos = cl; g_hasGaragePos = true;
    }
    bool init() {
        if (!GJGarageLayer::init()) return false;
        auto ws = CCDirector::get()->getWinSize();
        auto* m = CCMenu::create();
        m->setID("garage-unlock-circle-menu");
        m->setPosition(g_hasGaragePos ? g_garagePos : CCPoint{ ws.width * 0.85f, ws.height * 0.85f });
        this->addChild(m, 30);
        m_fields->m_menu = m;
        rebuildGarage();
        if (auto* d = DragCtrl::create(m, m, &g_garagePos, &g_hasGaragePos, 26.f)) this->addChild(d, 31);
        return true;
    }
};
