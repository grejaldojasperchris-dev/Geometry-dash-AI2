#include <Geode/Geode.hpp>
#include <Geode/modify/PauseLayer.hpp>
#include <Geode/modify/PlayLayer.hpp>
#include <Geode/modify/EditLevelLayer.hpp>
#include <Geode/modify/GJGarageLayer.hpp>
#include <Geode/modify/GameManager.hpp>
#include <algorithm>
#include <cmath>
#include <string>

using namespace geode::prelude;

namespace {
    bool g_noclipEnabled = false;
    bool g_uploadNoVerifyEnabled = false;
    bool g_unlockAllIconsEnabled = false;

    CCPoint g_pauseMenuPos{ 0.f, 0.f };
    bool g_hasPauseMenuPos = false;

    CCPoint g_editMenuPos{ 0.f, 0.f };
    bool g_hasEditMenuPos = false;

    CCPoint g_garageMenuPos{ 0.f, 0.f };
    bool g_hasGarageMenuPos = false;

    CCPoint clampPosToScreen(CCPoint pos, CCNode* node) {
        auto winSize = CCDirector::get()->getWinSize();
        float halfW = 36.f;
        float halfH = 18.f;

        if (node) {
            auto sz = node->getContentSize();
            float sx = std::abs(node->getScaleX());
            float sy = std::abs(node->getScaleY());
            if (sz.width > 0.f) halfW = (sz.width * sx) * 0.5f;
            if (sz.height > 0.f) halfH = (sz.height * sy) * 0.5f;
        }

        halfW = std::min(halfW, winSize.width * 0.45f);
        halfH = std::min(halfH, winSize.height * 0.45f);

        float minX = halfW + 4.f;
        float maxX = std::max(minX, winSize.width - halfW - 4.f);
        float minY = halfH + 4.f;
        float maxY = std::max(minY, winSize.height - halfH - 4.f);

        return CCPoint{
            std::clamp(pos.x, minX, maxX),
            std::clamp(pos.y, minY, maxY)
        };
    }

    CCNode* findReplayNode(CCNode* parent) {
        if (!parent) return nullptr;

        if (auto* byId = parent->getChildByIDRecursive("replay-button")) {
            return byId;
        }
        if (auto* byAltId = parent->getChildByIDRecursive("restart-button")) {
            return byAltId;
        }

        auto* children = parent->getChildren();
        if (!children) return nullptr;

        for (unsigned int i = 0; i < children->count(); ++i) {
            auto* child = dynamic_cast<CCNode*>(children->objectAtIndex(i));
            if (!child) continue;

            if (auto* found = findReplayNode(child)) {
                return found;
            }
        }
        return nullptr;
    }

    template <typename Callback>
    CCMenuItemSpriteExtra* createActionButton(
        const std::string& text,
        ccColor3B color,
        const std::string& id,
        Callback&& cb
    ) {
        auto* label = CCLabelBMFont::create(text.c_str(), "bigFont.fnt");
        if (!label) return nullptr;

        label->setScale(0.38f);
        label->setColor(color);

        auto* btn = CCMenuItemExt::createSpriteExtra(label, std::forward<Callback>(cb));
        if (btn) {
            btn->setID(id);
        }
        return btn;
    }

    template <typename Callback>
    CCMenuItemSpriteExtra* createLabeledToggleButton(
        const std::string& labelText,
        bool enabled,
        const std::string& id,
        Callback&& cb
    ) {
        std::string fullText = labelText + (enabled ? ": ON" : ": OFF");
        ccColor3B color = enabled ? ccColor3B{ 95, 255, 135 } : ccColor3B{ 255, 115, 115 };
        return createActionButton(fullText, color, id, std::forward<Callback>(cb));
    }

    class DraggableMenuController : public CCLayer {
    public:
        CCMenu* m_targetMenu = nullptr;
        CCNode* m_boundsRef = nullptr;
        CCPoint* m_savedPosPtr = nullptr;
        bool* m_hasSavedPtr = nullptr;
        bool m_tracking = false;
        bool m_didDrag = false;
        CCPoint m_startTouch{ 0.f, 0.f };
        CCPoint m_startMenuPos{ 0.f, 0.f };

        static DraggableMenuController* create(
            CCMenu* menu,
            CCNode* boundsRef,
            CCPoint* savedPosPtr,
            bool* hasSavedPtr
        ) {
            auto* ret = new DraggableMenuController();
            if (ret && ret->init()) {
                ret->autorelease();
                ret->m_targetMenu = menu;
                ret->m_boundsRef = boundsRef;
                ret->m_savedPosPtr = savedPosPtr;
                ret->m_hasSavedPtr = hasSavedPtr;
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

        bool touchHitsMenu(CCTouch* touch) {
            if (!m_targetMenu || !m_targetMenu->isVisible()) return false;
            CCPoint localPt = m_targetMenu->convertToNodeSpace(touch->getLocation());
            float halfW = 65.f;
            float halfH = 42.f;
            if (m_boundsRef) {
                auto sz = m_boundsRef->getContentSize();
                float sx = std::abs(m_boundsRef->getScaleX());
                float sy = std::abs(m_boundsRef->getScaleY());
                halfW = std::max(halfW, (sz.width * sx) * 0.55f);
                halfH = std::max(halfH, (sz.height * sy) * 0.55f);
            }
            return (std::abs(localPt.x) <= halfW && std::abs(localPt.y) <= halfH);
        }

        bool ccTouchBegan(CCTouch* touch, CCEvent*) override {
            if (!touchHitsMenu(touch)) return false;
            m_tracking = true;
            m_didDrag = false;
            m_startTouch = touch->getLocation();
            m_startMenuPos = m_targetMenu->getPosition();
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
                    CCPoint{ m_startMenuPos.x + delta.x, m_startMenuPos.y + delta.y },
                    m_boundsRef ? m_boundsRef : m_targetMenu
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
}

class $modify(NoclipPlayLayer, PlayLayer) {
    void destroyPlayer(PlayerObject* player, GameObject* object) {
        if (g_noclipEnabled) {
            return;
        }
        PlayLayer::destroyPlayer(player, object);
    }
};

class $modify(ModPauseLayer, PauseLayer) {
    struct Fields {
        CCMenu* m_menu = nullptr;
    };

    void triggerInstantWin() {
        auto* playLayer = PlayLayer::get();
        this->onResume(nullptr);
        if (playLayer) {
            playLayer->playEndAnimation();
        }
    }

    void rebuildPauseButtons() {
        if (!m_fields->m_menu) return;
        m_fields->m_menu->removeAllChildren();

        auto* noclipBtn = createLabeledToggleButton(
            "Noclip",
            g_noclipEnabled,
            "noclip-toggle-btn",
            [this](CCMenuItemSpriteExtra*) {
                g_noclipEnabled = !g_noclipEnabled;
                this->rebuildPauseButtons();
            }
        );
        auto* winBtn = createActionButton(
            "Win",
            ccColor3B{ 110, 210, 255 },
            "instant-win-btn",
            [this](CCMenuItemSpriteExtra*) {
                this->triggerInstantWin();
            }
        );

        if (noclipBtn) {
            noclipBtn->setPosition(CCPoint{ 0.f, 16.f });
            m_fields->m_menu->addChild(noclipBtn);
        }
        if (winBtn) {
            winBtn->setPosition(CCPoint{ 0.f, -16.f });
            m_fields->m_menu->addChild(winBtn);
        }

        CCPoint clamped = clampPosToScreen(
            m_fields->m_menu->getPosition(),
            noclipBtn ? static_cast<CCNode*>(noclipBtn) : static_cast<CCNode*>(m_fields->m_menu)
        );
        m_fields->m_menu->setPosition(clamped);
        g_pauseMenuPos = clamped;
        g_hasPauseMenuPos = true;
    }

    void customSetup() {
        PauseLayer::customSetup();

        auto winSize = CCDirector::get()->getWinSize();
        CCPoint initPos{ winSize.width * 0.75f, winSize.height * 0.5f };

        if (g_hasPauseMenuPos) {
            initPos = g_pauseMenuPos;
        } else if (auto* replayNode = findReplayNode(this)) {
            if (auto* replayParent = replayNode->getParent()) {
                auto worldPt = replayParent->convertToWorldSpace(replayNode->getPosition());
                float replayHalfW = (replayNode->getContentSize().width * replayNode->getScaleX()) * 0.5f;
                initPos = CCPoint{ worldPt.x + replayHalfW + 52.f, worldPt.y };
            }
        }

        auto* menu = CCMenu::create();
        menu->setID("pause-mod-menu");
        this->addChild(menu, 30);
        m_fields->m_menu = menu;

        menu->setPosition(initPos);
        this->rebuildPauseButtons();

        if (auto* drag = DraggableMenuController::create(menu, menu, &g_pauseMenuPos, &g_hasPauseMenuPos)) {
            this->addChild(drag, 31);
        }
    }
};

class $modify(NoVerifyEditLevelLayer, EditLevelLayer) {
    struct Fields {
        CCMenu* m_menu = nullptr;
    };

    void rebuildEditButton() {
        if (!m_fields->m_menu) return;
        m_fields->m_menu->removeAllChildren();

        auto* btn = createLabeledToggleButton(
            "No Verify",
            g_uploadNoVerifyEnabled,
            "no-verify-toggle-btn",
            [this](CCMenuItemSpriteExtra*) {
                g_uploadNoVerifyEnabled = !g_uploadNoVerifyEnabled;
                if (this->m_level && g_uploadNoVerifyEnabled) {
                    this->m_level->m_isVerified = true;
                }
                this->rebuildEditButton();
            }
        );
        if (btn) {
            btn->setPosition(CCPoint{ 0.f, 0.f });
            m_fields->m_menu->addChild(btn);
            CCPoint clamped = clampPosToScreen(m_fields->m_menu->getPosition(), btn);
            m_fields->m_menu->setPosition(clamped);
            g_editMenuPos = clamped;
            g_hasEditMenuPos = true;
        }
    }

    bool init(GJGameLevel* level) {
        if (!EditLevelLayer::init(level)) return false;

        if (this->m_level && g_uploadNoVerifyEnabled) {
            this->m_level->m_isVerified = true;
        }

        auto winSize = CCDirector::get()->getWinSize();
        CCPoint initPos = g_hasEditMenuPos
            ? g_editMenuPos
            : CCPoint{ winSize.width * 0.82f, winSize.height * 0.25f };

        auto* menu = CCMenu::create();
        menu->setID("edit-noverify-menu");
        menu->setPosition(initPos);
        this->addChild(menu, 30);
        m_fields->m_menu = menu;

        this->rebuildEditButton();

        if (auto* drag = DraggableMenuController::create(menu, menu, &g_editMenuPos, &g_hasEditMenuPos)) {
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

    void rebuildGarageButton() {
        if (!m_fields->m_menu) return;
        m_fields->m_menu->removeAllChildren();

        auto* btn = createLabeledToggleButton(
            "All Icons",
            g_unlockAllIconsEnabled,
            "all-icons-toggle-btn",
            [this](CCMenuItemSpriteExtra*) {
                g_unlockAllIconsEnabled = !g_unlockAllIconsEnabled;
                this->rebuildGarageButton();
            }
        );
        if (btn) {
            btn->setPosition(CCPoint{ 0.f, 0.f });
            m_fields->m_menu->addChild(btn);
            CCPoint clamped = clampPosToScreen(m_fields->m_menu->getPosition(), btn);
            m_fields->m_menu->setPosition(clamped);
            g_garageMenuPos = clamped;
            g_hasGarageMenuPos = true;
        }
    }

    bool init() {
        if (!GJGarageLayer::init()) return false;

        auto winSize = CCDirector::get()->getWinSize();
        CCPoint initPos = g_hasGarageMenuPos
            ? g_garageMenuPos
            : CCPoint{ winSize.width * 0.82f, winSize.height * 0.85f };

        auto* menu = CCMenu::create();
        menu->setID("garage-unlock-menu");
        menu->setPosition(initPos);
        this->addChild(menu, 30);
        m_fields->m_menu = menu;

        this->rebuildGarageButton();

        if (auto* drag = DraggableMenuController::create(menu, menu, &g_garageMenuPos, &g_hasGarageMenuPos)) {
            this->addChild(drag, 31);
        }

        return true;
    }
};
