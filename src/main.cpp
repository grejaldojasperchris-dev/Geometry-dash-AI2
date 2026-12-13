#include <Geode/Geode.hpp>
#include <Geode/modify/PauseLayer.hpp>
#include <Geode/modify/PlayLayer.hpp>
#include <Geode/modify/EditLevelLayer.hpp>
#include <Geode/modify/GJGarageLayer.hpp>
#include <Geode/modify/GameManager.hpp>
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <functional>
#include <string>

using namespace geode::prelude;

namespace {
    bool g_noclipEnabled = false;
    bool g_autoCoinsEnabled = false;
    bool g_uploadNoVerifyEnabled = false;
    bool g_unlockAllIconsEnabled = false;

    float g_customSpeed = 1.0f;
    bool g_speedOverrideActive = false;
    std::string g_speedInputText = "1.5";

    CCPoint g_noclipPos{ 0.f, 0.f };
    bool g_hasNoclipPos = false;

    CCPoint g_winPos{ 0.f, 0.f };
    bool g_hasWinPos = false;

    CCPoint g_coinsPos{ 0.f, 0.f };
    bool g_hasCoinsPos = false;

    CCPoint g_setSpeedPos{ 0.f, 0.f };
    bool g_hasSetSpeedPos = false;

    CCPoint g_resetSpeedPos{ 0.f, 0.f };
    bool g_hasResetSpeedPos = false;

    CCPoint g_editBtnPos{ 0.f, 0.f };
    bool g_hasEditBtnPos = false;

    CCPoint g_garageBtnPos{ 0.f, 0.f };
    bool g_hasGarageBtnPos = false;

    CCPoint clampPosToScreen(CCPoint pos, CCNode* node, float radius = 26.f) {
        auto winSize = CCDirector::get()->getWinSize();
        float r = radius;

        if (node) {
            auto sz = node->getContentSize();
            float sx = std::abs(node->getScaleX());
            float sy = std::abs(node->getScaleY());
            float maxSide = std::max(sz.width * sx, sz.height * sy);
            if (maxSide > 1.f) {
                r = maxSide * 0.5f;
            }
        }

        r = std::min(r, std::min(winSize.width, winSize.height) * 0.4f);

        float minX = r + 4.f;
        float maxX = std::max(minX, winSize.width - r - 4.f);
        float minY = r + 4.f;
        float maxY = std::max(minY, winSize.height - r - 4.f);

        return CCPoint{
            std::clamp(pos.x, minX, maxX),
            std::clamp(pos.y, minY, maxY)
        };
    }

    CCNode* createCircleWithText(
        const std::string& text,
        ccColor3B circleColor,
        ccColor3B textColor,
        float radius = 25.f
    ) {
        auto* container = CCNode::create();
        float diameter = radius * 2.f;
        container->setContentSize(CCSize{ diameter, diameter });
        container->setAnchorPoint(CCPoint{ 0.5f, 0.5f });

        auto* circle = CCDrawNode::create();
        if (circle) {
            ccColor4F fillCol{
                circleColor.r / 255.f,
                circleColor.g / 255.f,
                circleColor.b / 255.f,
                0.92f
            };
            ccColor4F borderCol{ 1.f, 1.f, 1.f, 0.85f };
            circle->drawCircle(CCPoint{ radius, radius }, radius, fillCol, 1.5f, borderCol, 24);
            circle->setPosition(CCPoint{ 0.f, 0.f });
            container->addChild(circle, 1);
        }

        auto* label = CCLabelBMFont::create(text.c_str(), "bigFont.fnt");
        if (label) {
            label->setColor(textColor);
            label->setPosition(CCPoint{ radius, radius });
            float maxTextW = diameter * 0.82f;
            float baseScale = 0.28f;
            if (label->getContentSize().width > 0.f) {
                float fitScale = maxTextW / label->getContentSize().width;
                label->setScale(std::min(baseScale, fitScale));
            } else {
                label->setScale(baseScale);
            }
            container->addChild(label, 2);
        }

        return container;
    }

    class SingleButtonDragController : public CCLayer {
    public:
        CCMenu* m_targetMenu = nullptr;
        CCNode* m_boundsRef = nullptr;
        CCPoint* m_savedPosPtr = nullptr;
        bool* m_hasSavedPtr = nullptr;
        float m_radius = 25.f;
        bool m_tracking = false;
        bool m_didDrag = false;
        CCPoint m_startTouch{ 0.f, 0.f };
        CCPoint m_startPos{ 0.f, 0.f };

        static SingleButtonDragController* create(
            CCMenu* menu,
            CCNode* boundsRef,
            CCPoint* savedPosPtr,
            bool* hasSavedPtr,
            float radius = 25.f
        ) {
            auto* ret = new SingleButtonDragController();
            if (ret && ret->init()) {
                ret->autorelease();
                ret->m_targetMenu = menu;
                ret->m_boundsRef = boundsRef;
                ret->m_savedPosPtr = savedPosPtr;
                ret->m_hasSavedPtr = hasSavedPtr;
                ret->m_radius = radius;
                ret->setTouchEnabled(true);
                return ret;
            }
            CC_SAFE_DELETE(ret);
            return nullptr;
        }

        void registerWithTouchDispatcher() override {
            CCTouchDispatcher::get()->addTargetedDelegate(this, -600, false);
        }

        void onExit() override {
            CCTouchDispatcher::get()->removeDelegate(this);
            CCLayer::onExit();
        }

        bool hitsThisButton(CCTouch* touch) {
            if (!m_targetMenu || !m_targetMenu->isVisible()) return false;
            CCPoint localPt = m_targetMenu->convertToNodeSpace(touch->getLocation());
            float r = m_radius * 1.15f;
            return (std::abs(localPt.x) <= r && std::abs(localPt.y) <= r);
        }

        bool ccTouchBegan(CCTouch* touch, CCEvent*) override {
            if (!hitsThisButton(touch)) return false;
            m_tracking = true;
            m_didDrag = false;
            m_startTouch = touch->getLocation();
            m_startPos = m_targetMenu->getPosition();
            return true;
        }

        void ccTouchMoved(CCTouch* touch, CCEvent*) override {
            if (!m_tracking || !m_targetMenu) return;
            CCPoint cur = touch->getLocation();
            CCPoint delta{ cur.x - m_startTouch.x, cur.y - m_startTouch.y };
            if (std::hypot(delta.x, delta.y) > 10.f) {
                m_didDrag = true;
            }
            if (m_didDrag) {
                CCPoint clamped = clampPosToScreen(
                    CCPoint{ m_startPos.x + delta.x, m_startPos.y + delta.y },
                    m_boundsRef ? m_boundsRef : m_targetMenu,
                    m_radius
                );
                m_targetMenu->setPosition(clamped);
                if (m_savedPosPtr) *m_savedPosPtr = clamped;
                if (m_hasSavedPtr) *m_hasSavedPtr = true;
            }
        }

        void ccTouchEnded(CCTouch*, CCEvent*) override {
            m_tracking = false;
            m_didDrag = false;
        }

        void ccTouchCancelled(CCTouch*, CCEvent*) override {
            m_tracking = false;
            m_didDrag = false;
        }
    };

    void applySpeedToPlayLayer(PlayLayer* pl) {
        if (!pl) return;
        float targetSpeed = g_speedOverrideActive ? g_customSpeed : 1.0f;
        CCDirector::get()->getScheduler()->setTimeScale(targetSpeed);
        if (pl->m_player1) {
            pl->m_player1->m_playerSpeed = targetSpeed;
        }
        if (pl->m_player2) {
            pl->m_player2->m_playerSpeed = targetSpeed;
        }
    }
}

class $modify(ModPlayLayer, PlayLayer) {
    void destroyPlayer(PlayerObject* player, GameObject* object) {
        if (g_noclipEnabled) {
            return;
        }
        PlayLayer::destroyPlayer(player, object);
    }

    void update(float dt) {
        PlayLayer::update(dt);

        if (g_speedOverrideActive) {
            CCDirector::get()->getScheduler()->setTimeScale(g_customSpeed);
            if (this->m_player1) {
                this->m_player1->m_playerSpeed = g_customSpeed;
            }
            if (this->m_player2) {
                this->m_player2->m_playerSpeed = g_customSpeed;
            }
        }

        if (g_autoCoinsEnabled && this->m_player1 && this->m_objects) {
            auto pPos = this->m_player1->getPosition();
            for (unsigned int i = 0; i < this->m_objects->count(); ++i) {
                auto* obj = dynamic_cast<GameObject*>(this->m_objects->objectAtIndex(i));
                if (!obj) continue;
                if (obj->m_objectType == GameObjectType::UserCoin || obj->m_objectType == GameObjectType::SecretCoin) {
                    if (obj->isVisible()) {
                        obj->setPosition(pPos);
                    }
                }
            }
        }
    }
};

class $modify(ModPauseLayer, PauseLayer) {
    struct Fields {
        bool m_panelOpen = false;
        CCNode* m_panelContainer = nullptr;
        CCTextInputNode* m_speedInput = nullptr;
    };

    void closePauseAndRun(const std::function<void(PlayLayer*)>& actionFn) {
        auto* pl = GameManager::get()->getPlayLayer();
        this->onResume(nullptr);
        if (actionFn) {
            actionFn(pl);
        }
    }

    void addIndependentCircleButton(
        CCNode* parent,
        const std::string& id,
        const std::string& label,
        ccColor3B circleCol,
        ccColor3B textCol,
        CCPoint defaultPos,
        CCPoint* savedPos,
        bool* hasSavedPos,
        float radius,
        const std::function<void(CCMenuItemSpriteExtra*)>& onClick
    ) {
        if (!parent) return;

        auto* vis = createCircleWithText(label, circleCol, textCol, radius);
        if (!vis) return;

        auto* btn = CCMenuItemExt::createSpriteExtra(vis, onClick);
        if (!btn) return;
        btn->setID(id);
        btn->setPosition(CCPoint{ 0.f, 0.f });

        auto* menu = CCMenu::create();
        menu->setID(id + "-menu");
        menu->addChild(btn);

        CCPoint startPos = (hasSavedPos && *hasSavedPos) ? *savedPos : defaultPos;
        CCPoint clamped = clampPosToScreen(startPos, vis, radius);
        menu->setPosition(clamped);
        if (savedPos) *savedPos = clamped;
        if (hasSavedPos) *hasSavedPos = true;

        parent->addChild(menu, 35);

        if (auto* drag = SingleButtonDragController::create(menu, vis, savedPos, hasSavedPos, radius)) {
            parent->addChild(drag, 36);
        }
    }

    void rebuildPausePanel() {
        if (!m_fields->m_panelContainer) return;
        m_fields->m_panelContainer->removeAllChildren();
        m_fields->m_panelContainer->setVisible(m_fields->m_panelOpen);
        m_fields->m_speedInput = nullptr;

        if (!m_fields->m_panelOpen) return;

        auto winSize = CCDirector::get()->getWinSize();
        float r = 24.f;

        addIndependentCircleButton(
            m_fields->m_panelContainer,
            "noclip-circle-btn",
            g_noclipEnabled ? "Noclip\nON" : "Noclip\nOFF",
            g_noclipEnabled ? ccColor3B{ 35, 130, 55 } : ccColor3B{ 130, 40, 40 },
            g_noclipEnabled ? ccColor3B{ 130, 255, 160 } : ccColor3B{ 255, 140, 140 },
            CCPoint{ winSize.width * 0.62f, winSize.height * 0.66f },
            &g_noclipPos,
            &g_hasNoclipPos,
            r,
            [this](CCMenuItemSpriteExtra*) {
                g_noclipEnabled = !g_noclipEnabled;
                this->rebuildPausePanel();
            }
        );

        addIndependentCircleButton(
            m_fields->m_panelContainer,
            "win-circle-btn",
            "Win",
            ccColor3B{ 35, 105, 155 },
            ccColor3B{ 150, 230, 255 },
            CCPoint{ winSize.width * 0.74f, winSize.height * 0.66f },
            &g_winPos,
            &g_hasWinPos,
            r,
            [this](CCMenuItemSpriteExtra*) {
                this->closePauseAndRun([](PlayLayer* pl) {
                    if (pl) {
                        pl->levelComplete();
                    }
                });
            }
        );

        addIndependentCircleButton(
            m_fields->m_panelContainer,
            "coins-circle-btn",
            g_autoCoinsEnabled ? "Coins\nON" : "Coins\nOFF",
            g_autoCoinsEnabled ? ccColor3B{ 135, 115, 25 } : ccColor3B{ 95, 50, 50 },
            g_autoCoinsEnabled ? ccColor3B{ 255, 235, 120 } : ccColor3B{ 255, 155, 155 },
            CCPoint{ winSize.width * 0.86f, winSize.height * 0.66f },
            &g_coinsPos,
            &g_hasCoinsPos,
            r,
            [this](CCMenuItemSpriteExtra*) {
                g_autoCoinsEnabled = !g_autoCoinsEnabled;
                this->rebuildPausePanel();
            }
        );

        auto* inputBg = CCSprite::create("square02_small.png");
        if (inputBg) {
            inputBg->setScaleX(1.35f);
            inputBg->setScaleY(0.75f);
            inputBg->setOpacity(180);
            CCPoint boxPos = clampPosToScreen(
                CCPoint{ winSize.width * 0.62f, winSize.height * 0.44f },
                inputBg,
                22.f
            );
            inputBg->setPosition(boxPos);
            m_fields->m_panelContainer->addChild(inputBg, 34);

            auto* input = CCTextInputNode::create(68.f, 24.f, "Speed", "bigFont.fnt");
            if (input) {
                input->setString(g_speedInputText.c_str());
                input->setPosition(boxPos);
                m_fields->m_panelContainer->addChild(input, 35);
                m_fields->m_speedInput = input;
            }
        }

        addIndependentCircleButton(
            m_fields->m_panelContainer,
            "set-speed-circle-btn",
            "Set\nSpd",
            ccColor3B{ 45, 125, 110 },
            ccColor3B{ 140, 255, 235 },
            CCPoint{ winSize.width * 0.75f, winSize.height * 0.44f },
            &g_setSpeedPos,
            &g_hasSetSpeedPos,
            r,
            [this](CCMenuItemSpriteExtra*) {
                if (m_fields->m_speedInput) {
                    const char* raw = m_fields->m_speedInput->getString();
                    if (raw && raw[0] != '\0') {
                        g_speedInputText = raw;
                    }
                }
                float parsed = std::strtof(g_speedInputText.c_str(), nullptr);
                if (parsed > 0.05f && parsed <= 10.0f) {
                    g_customSpeed = parsed;
                    g_speedOverrideActive = true;
                }
                this->closePauseAndRun([](PlayLayer* pl) {
                    applySpeedToPlayLayer(pl);
                });
            }
        );

        addIndependentCircleButton(
            m_fields->m_panelContainer,
            "reset-speed-circle-btn",
            "Reset\nSpd",
            ccColor3B{ 120, 75, 40 },
            ccColor3B{ 255, 200, 140 },
            CCPoint{ winSize.width * 0.87f, winSize.height * 0.44f },
            &g_resetSpeedPos,
            &g_hasResetSpeedPos,
            r,
            [this](CCMenuItemSpriteExtra*) {
                g_customSpeed = 1.0f;
                g_speedOverrideActive = false;
                g_speedInputText = "1.0";
                this->closePauseAndRun([](PlayLayer* pl) {
                    applySpeedToPlayLayer(pl);
                });
            }
        );
    }

    void customSetup() {
        PauseLayer::customSetup();

        auto winSize = CCDirector::get()->getWinSize();

        auto* gearSpr = CCSprite::createWithSpriteFrameName("GJ_optionsBtn_001.png");
        if (!gearSpr) {
            gearSpr = CCSprite::create("GJ_button_01.png");
        }
        if (gearSpr) {
            gearSpr->setScale(0.75f);
            auto* gearBtn = CCMenuItemExt::createSpriteExtra(gearSpr, [this](CCMenuItemSpriteExtra*) {
                m_fields->m_panelOpen = !m_fields->m_panelOpen;
                this->rebuildPausePanel();
            });
            if (gearBtn) {
                gearBtn->setID("pause-mod-settings-btn");
                auto* fixedMenu = CCMenu::create();
                fixedMenu->setID("pause-mod-settings-menu");
                CCPoint fixedPos = clampPosToScreen(
                    CCPoint{ winSize.width * 0.88f, winSize.height * 0.82f },
                    gearSpr,
                    24.f
                );
                fixedMenu->setPosition(fixedPos);
                fixedMenu->addChild(gearBtn);
                this->addChild(fixedMenu, 34);
            }
        }

        auto* panel = CCNode::create();
        panel->setID("pause-mod-panel");
        panel->setVisible(false);
        this->addChild(panel, 35);
        m_fields->m_panelContainer = panel;
    }
};

class $modify(NoVerifyEditLevelLayer, EditLevelLayer) {
    struct Fields {
        CCMenu* m_menu = nullptr;
    };

    void rebuildEditCircle() {
        if (!m_fields->m_menu) return;
        m_fields->m_menu->removeAllChildren();

        float r = 26.f;
        auto* vis = createCircleWithText(
            g_uploadNoVerifyEnabled ? "NoVer\nON" : "NoVer\nOFF",
            g_uploadNoVerifyEnabled ? ccColor3B{ 35, 130, 55 } : ccColor3B{ 130, 40, 40 },
            g_uploadNoVerifyEnabled ? ccColor3B{ 130, 255, 160 } : ccColor3B{ 255, 140, 140 },
            r
        );
        if (!vis) return;

        auto* btn = CCMenuItemExt::createSpriteExtra(vis, [this](CCMenuItemSpriteExtra*) {
            g_uploadNoVerifyEnabled = !g_uploadNoVerifyEnabled;
            if (this->m_level && g_uploadNoVerifyEnabled) {
                this->m_level->m_isVerified = true;
            }
            this->rebuildEditCircle();
        });
        if (!btn) return;
        btn->setID("no-verify-circle-btn");
        btn->setPosition(CCPoint{ 0.f, 0.f });
        m_fields->m_menu->addChild(btn);

        CCPoint clamped = clampPosToScreen(m_fields->m_menu->getPosition(), vis, r);
        m_fields->m_menu->setPosition(clamped);
        g_editBtnPos = clamped;
        g_hasEditBtnPos = true;
    }

    bool init(GJGameLevel* level) {
        if (!EditLevelLayer::init(level)) return false;

        if (this->m_level && g_uploadNoVerifyEnabled) {
            this->m_level->m_isVerified = true;
        }

        auto winSize = CCDirector::get()->getWinSize();
        CCPoint initPos = g_hasEditBtnPos
            ? g_editBtnPos
            : CCPoint{ winSize.width * 0.85f, winSize.height * 0.25f };

        auto* menu = CCMenu::create();
        menu->setID("edit-noverify-circle-menu");
        menu->setPosition(initPos);
        this->addChild(menu, 30);
        m_fields->m_menu = menu;

        this->rebuildEditCircle();

        if (auto* drag = SingleButtonDragController::create(menu, menu, &g_editBtnPos, &g_hasEditBtnPos, 26.f)) {
            this->addChild(drag, 31);
        }

        return true;
    }
};

class $modify(UnlockIconsGameManager, GameManager) {
    bool isIconUnlocked(int id, IconType type) {
        if (g_unlockAllIconsEnabled) {
            return true;
        }
        return GameManager::isIconUnlocked(id, type);
    }

    bool isColorUnlocked(int id, UnlockType type) {
        if (g_unlockAllIconsEnabled) {
            return true;
        }
        return GameManager::isColorUnlocked(id, type);
    }
};

class $modify(UnlockIconsGarageLayer, GJGarageLayer) {
    struct Fields {
        CCMenu* m_menu = nullptr;
    };

    void rebuildGarageCircle() {
        if (!m_fields->m_menu) return;
        m_fields->m_menu->removeAllChildren();

        float r = 26.f;
        auto* vis = createCircleWithText(
            g_unlockAllIconsEnabled ? "Icons\nON" : "Icons\nOFF",
            g_unlockAllIconsEnabled ? ccColor3B{ 35, 130, 55 } : ccColor3B{ 130, 40, 40 },
            g_unlockAllIconsEnabled ? ccColor3B{ 130, 255, 160 } : ccColor3B{ 255, 140, 140 },
            r
        );
        if (!vis) return;

        auto* btn = CCMenuItemExt::createSpriteExtra(vis, [this](CCMenuItemSpriteExtra*) {
            g_unlockAllIconsEnabled = !g_unlockAllIconsEnabled;
            this->rebuildGarageCircle();
        });
        if (!btn) return;
        btn->setID("all-icons-circle-btn");
        btn->setPosition(CCPoint{ 0.f, 0.f });
        m_fields->m_menu->addChild(btn);

        CCPoint clamped = clampPosToScreen(m_fields->m_menu->getPosition(), vis, r);
        m_fields->m_menu->setPosition(clamped);
        g_garageBtnPos = clamped;
        g_hasGarageBtnPos = true

local function rebuildGarageCircle(garageLayer)
	if not garageLayer or not garageLayer._menu then
		return
	end

	garageLayer._menu:ClearAllChildren()

	local radius = 26
	local text = if g_unlockAllIconsEnabled then "Icons\nON" else "Icons\nOFF"
	local circleColor = if g_unlockAllIconsEnabled then Color3.fromRGB(35, 130, 55) else Color3.fromRGB(130, 40, 40)
	local textColor = if g_unlockAllIconsEnabled then Color3.fromRGB(130, 255, 160) else Color3.fromRGB(255, 140, 140)

	local vis = createCircleWithText(text, circleColor, textColor, radius)
	if not vis then
		return
	end

	local btn = createSpriteExtraButton(vis, function()
		g_unlockAllIconsEnabled = not g_unlockAllIconsEnabled
		rebuildGarageCircle(garageLayer)
	end)
	if not btn then
		return
	end

	btn.Name = "all-icons-circle-btn"
	btn.Position = Vector2.new(0, 0)
	garageLayer._menu:AddChild(btn)

	local clamped = clampPosToScreen(garageLayer._menu.Position, radius)
	garageLayer._menu.Position = clamped
	g_garageBtnPos = clamped
	g_hasGarageBtnPos = true
end

local function initGarageLayer(garageLayer)
	local winSize = getWinSize()
	local initPos = if g_hasGarageBtnPos
		then g_garageBtnPos
		else Vector2.new(winSize.X * 0.85, winSize.Y * 0.85)

	local menu = createMenu()
	menu.Name = "garage-unlock-circle-menu"
	menu.Position = initPos
	garageLayer:AddChild(menu, 30)
	garageLayer._menu = menu

	rebuildGarageCircle(garageLayer)

	local drag = createSingleButtonDragController(menu, g_garageBtnPos, function(pos, hasPos)
		g_garageBtnPos = pos
		g_hasGarageBtnPos = hasPos
	end, 26)
	if drag then
		garageLayer:AddChild(drag, 31)
	end

	return true
end
