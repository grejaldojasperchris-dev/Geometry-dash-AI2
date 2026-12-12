#include <Geode/Geode.hpp>
#include <Geode/modify/PauseLayer.hpp>
#include <Geode/modify/PlayLayer.hpp>
#include <algorithm>
#include <cmath>

using namespace geode::prelude;

namespace {
    bool g_godmodeEnabled = false;
    CCPoint g_savedBtnPos{ 0.f, 0.f };
    bool g_hasSavedBtnPos = false;
    int g_flashFramesRemaining = 0;

    CCPoint clampPosToScreen(CCPoint pos, CCNode* node) {
        auto winSize = CCDirector::get()->getWinSize();
        float halfW = 24.f;
        float halfH = 24.f;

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

    CCSprite* createGodmodeButtonSprite(bool enabled) {
        auto* bg = CCSprite::create("GJ_button_01.png");
        if (!bg) {
            bg = CCSprite::createWithSpriteFrameName("GJ_button_01.png");
        }
        if (!bg) {
            return nullptr;
        }

        bg->setColor(enabled ? ccColor3B{ 85, 240, 120 } : ccColor3B{ 230, 120, 120 });

        auto* icon = CCSprite::createWithSpriteFrameName(
            enabled ? "GJ_checkOn_001.png" : "GJ_checkOff_001.png"
        );
        if (icon) {
            icon->setScale(0.75f);
            auto sz = bg->getContentSize();
            icon->setPosition(CCPoint{ sz.width * 0.5f, sz.height * 0.5f });
            bg->addChild(icon, 5);
        }

        return bg;
    }

    void slidePlayerOnHazard(PlayerObject* player, GameObject* object) {
        if (!player) return;

        auto pPos = player->getPosition();
        float slideY = 10.f;
        float slideX = 8.f;

        if (object) {
            auto oPos = object->getPosition();
            // If obstacle is above player, slide down; if at/below player, slide up
            if (oPos.y > pPos.y + 8.f) {
                slideY = -10.f;
            } else if (oPos.y < pPos.y - 8.f) {
                slideY = 10.f;
            } else {
                // Directly aligned: slide up when near bottom, down when high
                slideY = (pPos.y <= 95.f) ? 12.f : -12.f;
            }
        }

        if (g_flashFramesRemaining > 0) {
            --g_flashFramesRemaining;
            slideX = 22.f;
        }

        player->setPosition(CCPoint{ pPos.x + slideX, pPos.y + slideY });
    }
}

class $modify(GodmodePlayLayer, PlayLayer) {
    void destroyPlayer(PlayerObject* player, GameObject* object) {
        if (g_godmodeEnabled) {
            g_flashFramesRemaining = std::min(g_flashFramesRemaining + 2, 6);
            slidePlayerOnHazard(player, object);
            return;
        }
        PlayLayer::destroyPlayer(player, object);
    }
};

class GodmodeDragController : public CCLayer {
public:
    CCMenu* m_targetMenu = nullptr;
    CCMenuItemSpriteExtra* m_targetBtn = nullptr;
    bool m_tracking = false;
    bool m_didDrag = false;
    CCPoint m_startTouch{ 0.f, 0.f };
    CCPoint m_startMenuPos{ 0.f, 0.f };

    static GodmodeDragController* create(CCMenu* menu, CCMenuItemSpriteExtra* btn) {
        auto* ret = new GodmodeDragController();
        if (ret && ret->init()) {
            ret->autorelease();
            ret->m_targetMenu = menu;
            ret->m_targetBtn = btn;
            ret->setTouchEnabled(true);
            return ret;
        }
        CC_SAFE_DELETE(ret);
        return nullptr;
    }

    void registerWithTouchDispatcher() override {
        CCTouchDispatcher::get()->addTargetedDelegate(this, -600, true);
    }

    bool touchHitsButton(CCTouch* touch) {
        if (!m_targetMenu || !m_targetBtn || !m_targetMenu->isVisible() || !m_targetBtn->isVisible()) {
            return false;
        }
        CCPoint localPt = m_targetMenu->convertToNodeSpace(touch->getLocation());
        auto sz = m_targetBtn->getContentSize();
        float sx = std::abs(m_targetBtn->getScaleX());
        float sy = std::abs(m_targetBtn->getScaleY());
        float halfW = std::max(24.f, (sz.width * sx) * 0.55f);
        float halfH = std::max(24.f, (sz.height * sy) * 0.55f);
        return (std::abs(localPt.x) <= halfW && std::abs(localPt.y) <= halfH);
    }

    bool ccTouchBegan(CCTouch* touch, CCEvent*) override {
        if (!touchHitsButton(touch)) {
            return false;
        }
        m_tracking = true;
        m_didDrag = false;
        m_startTouch = touch->getLocation();
        m_startMenuPos = m_targetMenu->getPosition();
        if (m_targetBtn) {
            m_targetBtn->selected();
        }
        return true;
    }

    void ccTouchMoved(CCTouch* touch, CCEvent*) override {
        if (!m_tracking || !m_targetMenu) return;
        CCPoint cur = touch->getLocation();
        CCPoint delta{ cur.x - m_startTouch.x, cur.y - m_startTouch.y };
        if (std::hypot(delta.x, delta.y) > 10.f) {
            m_didDrag = true;
            if (m_targetBtn) {
                m_targetBtn->unselected();
            }
        }
        if (m_didDrag) {
            CCPoint clamped = clampPosToScreen(
                CCPoint{ m_startMenuPos.x + delta.x, m_startMenuPos.y + delta.y },
                m_targetBtn
            );
            m_targetMenu->setPosition(clamped);
            g_savedBtnPos = clamped;
            g_hasSavedBtnPos = true;
        }
    }

    void ccTouchEnded(CCTouch* touch, CCEvent*) override {
        if (!m_tracking) return;
        bool wasDrag = m_didDrag;
        m_tracking = false;
        m_didDrag = false;

        if (m_targetBtn) {
            m_targetBtn->unselected();
        }

        if (!wasDrag && m_targetBtn && touchHitsButton(touch)) {
            g_godmodeEnabled = !g_godmodeEnabled;
            m_targetBtn->activate();
        }
    }

    void ccTouchCancelled(CCTouch*, CCEvent*) override {
        m_tracking = false;
        m_didDrag = false;
        if (m_targetBtn) {
            m_targetBtn->unselected();
        }
    }
};

class $modify(GodmodePauseLayer, PauseLayer) {
    struct Fields {
        CCMenu* m_godMenu = nullptr;
        CCMenuItemSpriteExtra* m_godBtn = nullptr;
        GodmodeDragController* m_dragCtrl = nullptr;
    };

    void applyVisualState() {
        if (!m_fields->m_godMenu) return;

        m_fields->m_godMenu->removeAllChildren();
        m_fields->m_godBtn = nullptr;

        auto* spr = createGodmodeButtonSprite(g_godmodeEnabled);
        if (!spr) return;

        auto* btn = CCMenuItemExt::createSpriteExtra(spr, [this](CCMenuItemSpriteExtra*) {
            this->applyVisualState();
        });
        if (!btn) return;

        btn->setID("godmode-toggle-btn");
        btn->setPosition(CCPoint{ 0.f, 0.f });
        m_fields->m_godMenu->addChild(btn);
        m_fields->m_godBtn = btn;

        CCPoint safePos = clampPosToScreen(m_fields->m_godMenu->getPosition(), btn);
        m_fields->m_godMenu->setPosition(safePos);
        g_savedBtnPos = safePos;
        g_hasSavedBtnPos = true;

        if (m_fields->m_dragCtrl) {
            m_fields->m_dragCtrl->m_targetBtn = btn;
        }
    }

    void customSetup() {
        PauseLayer::customSetup();

        auto winSize = CCDirector::get()->getWinSize();
        CCPoint initialPos{ winSize.width * 0.72f, winSize.height * 0.5f - 25.f };

        if (g_hasSavedBtnPos) {
            initialPos = g_savedBtnPos;
        } else if (auto* replayNode = findReplayNode(this)) {
            if (auto* replayParent = replayNode->getParent()) {
                auto worldPt = replayParent->convertToWorldSpace(replayNode->getPosition());
                float replayHalfW = (replayNode->getContentSize().width * replayNode->getScaleX()) * 0.5f;
                initialPos = CCPoint{ worldPt.x + replayHalfW + 34.f, worldPt.y };
            }
        }

        auto* menu = CCMenu::create();
        menu->setID("godmode-toggle-menu");
        this->addChild(menu, 30);
        m_fields->m_godMenu = menu;

        auto* dragCtrl = GodmodeDragController::create(menu, nullptr);
        if (dragCtrl) {
            this->addChild(dragCtrl, 31);
            m_fields->m_dragCtrl = dragCtrl;
        }

        this->applyVisualState();

        CCPoint clampedInit = clampPosToScreen(initialPos, m_fields->m_godBtn);
        menu->setPosition(clampedInit);
        g_savedBtnPos = clampedInit;
        g_hasSavedBtnPos = true;
    }
};
