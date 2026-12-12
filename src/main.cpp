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

    CCPoint clampPosToScreen(CCPoint pos, CCNode* node) {
        auto winSize = CCDirector::get()->getWinSize();
        float halfW = 22.f;
        float halfH = 22.f;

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

        float clampedX = std::clamp(pos.x, minX, maxX);
        float clampedY = std::clamp(pos.y, minY, maxY);
        return CCPoint{ clampedX, clampedY };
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

        bg->setColor(enabled ? ccColor3B{ 90, 235, 125 } : ccColor3B{ 210, 210, 210 });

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
}

class $modify(GodmodePlayLayer, PlayLayer) {
    void destroyPlayer(PlayerObject* player, GameObject* object) {
        if (g_godmodeEnabled) {
            // Godmode ON: blocks stay solid, while hazards/spikes do not kill you
            return;
        }
        PlayLayer::destroyPlayer(player, object);
    }
};

// Touch handler layer that lets you drag the Godmode menu while clamping strictly inside screen bounds
class DraggableGodmodeLayer : public CCLayer {
public:
    CCMenu* m_targetMenu = nullptr;
    CCNode* m_boundsRefNode = nullptr;
    bool m_dragging = false;
    bool m_moved = false;
    CCPoint m_touchStartWorld{ 0.f, 0.f };
    CCPoint m_menuStartPos{ 0.f, 0.f };

    static DraggableGodmodeLayer* create(CCMenu* menu, CCNode* boundsRefNode) {
        auto* ret = new DraggableGodmodeLayer();
        if (ret && ret->init()) {
            ret->autorelease();
            ret->m_targetMenu = menu;
            ret->m_boundsRefNode = boundsRefNode;
            ret->setTouchEnabled(true);
            return ret;
        }
        CC_SAFE_DELETE(ret);
        return nullptr;
    }

    void registerWithTouchDispatcher() override {
        CCTouchDispatcher::get()->addTargetedDelegate(this, -500, false);
    }

    bool hitTestMenu(CCTouch* touch) {
        if (!m_targetMenu || !m_targetMenu->isVisible()) return false;
        CCPoint localPt = m_targetMenu->convertToNodeSpace(touch->getLocation());
        float radius = 32.f;
        if (m_boundsRefNode) {
            auto sz = m_boundsRefNode->getContentSize();
            float sx = std::abs(m_boundsRefNode->getScaleX());
            float sy = std::abs(m_boundsRefNode->getScaleY());
            radius = std::max(24.f, std::max(sz.width * sx, sz.height * sy) * 0.55f);
        }
        return (std::abs(localPt.x) <= radius && std::abs(localPt.y) <= radius);
    }

    bool ccTouchBegan(CCTouch* touch, CCEvent*) override {
        if (!hitTestMenu(touch)) {
            return false;
        }
        m_dragging = true;
        m_moved = false;
        m_touchStartWorld = touch->getLocation();
        m_menuStartPos = m_targetMenu->getPosition();
        return true;
    }

    void ccTouchMoved(CCTouch* touch, CCEvent*) override {
        if (!m_dragging || !m_targetMenu) return;
        CCPoint curWorld = touch->getLocation();
        CCPoint delta{ curWorld.x - m_touchStartWorld.x, curWorld.y - m_touchStartWorld.y };
        if (std::hypot(delta.x, delta.y) > 6.f) {
            m_moved = true;
        }
        CCPoint nextPos{ m_menuStartPos.x + delta.x, m_menuStartPos.y + delta.y };
        CCPoint clamped = clampPosToScreen(nextPos, m_boundsRefNode);
        m_targetMenu->setPosition(clamped);
        g_savedBtnPos = clamped;
        g_hasSavedBtnPos = true;
    }

    void ccTouchEnded(CCTouch* touch, CCEvent*) override {
        if (!m_dragging) return;
        m_dragging = false;
        if (!m_moved && m_targetMenu) {
            // Treat a quick tap without dragging as a Godmode ON/OFF toggle
            g_godmodeEnabled = !g_godmodeEnabled;
            g_savedBtnPos = clampPosToScreen(m_targetMenu->getPosition(), m_boundsRefNode);
            g_hasSavedBtnPos = true;
            if (auto* pause = dynamic_cast<PauseLayer*>(this->getParent())) {
                // Rebuild visual cleanly
                auto* parentPause = static_cast<PauseLayer*>(pause);
                (void)parentPause;
            }
        }
    }

    void ccTouchCancelled(CCTouch* touch, CCEvent*) override {
        m_dragging = false;
    }
};

class $modify(GodmodePauseLayer, PauseLayer) {
    struct Fields {
        CCMenu* m_godMenu = nullptr;
        CCMenuItemSpriteExtra* m_godBtn = nullptr;
        DraggableGodmodeLayer* m_dragLayer = nullptr;
    };

    void rebuildGodmodeButton() {
        if (!m_fields->m_godMenu) return;

        m_fields->m_godMenu->removeAllChildren();
        m_fields->m_godBtn = nullptr;

        auto* spr = createGodmodeButtonSprite(g_godmodeEnabled);
        if (!spr) return;

        auto* btn = CCMenuItemExt::createSpriteExtra(spr, [this](CCMenuItemSpriteExtra*) {
            g_godmodeEnabled = !g_godmodeEnabled;
            this->rebuildGodmodeButton();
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

        if (m_fields->m_dragLayer) {
            m_fields->m_dragLayer->m_boundsRefNode = btn;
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

        this->rebuildGodmodeButton();

        CCPoint clampedInit = clampPosToScreen(initialPos, m_fields->m_godBtn);
        menu->setPosition(clampedInit);
        g_savedBtnPos = clampedInit;
        g_hasSavedBtnPos = true;

        auto* dragLayer = DraggableGodmodeLayer::create(menu, m_fields->m_godBtn);
        if (dragLayer) {
            this->addChild(dragLayer, 31);
            m_fields->m_dragLayer = dragLayer;
        }
    }
};
