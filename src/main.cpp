#include <Geode/Geode.hpp>
#include <Geode/modify/PauseLayer.hpp>
#include <Geode/modify/PlayLayer.hpp>

using namespace geode::prelude;

namespace {
    bool g_noclipEnabled = false;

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

            if (auto* sprite = dynamic_cast<CCSprite*>(child)) {
                auto frame = sprite->displayFrame();
                // GD's replay icon typically uses a circular arrow frame name
                if (frame) {
                    // Fallback check on child hierarchy below
                }
            }

            if (auto* found = findReplayNode(child)) {
                return found;
            }
        }
        return nullptr;
    }
}

class $modify(NoclipPlayLayer, PlayLayer) {
    void destroyPlayer(PlayerObject* player, GameObject* object) {
        if (g_noclipEnabled) {
            // Noclip ON: skip player death so you never die
            return;
        }
        // Noclip OFF: normal clip / death behavior
        PlayLayer::destroyPlayer(player, object);
    }
};

class $modify(NoclipPauseLayer, PauseLayer) {
    struct Fields {
        CCMenuItemSpriteExtra* m_noclipBtn = nullptr;
        CCMenu* m_noclipMenu = nullptr;
    };

    CCSprite* makeCircleButtonVisual(bool noclipOn) {
        // Use Geode's CircleButtonSprite if available in your v5.11.2 headers,
        // colored green/cyan when noclip is ON and gray/reddish when OFF.
        auto iconSpr = CCSprite::createWithSpriteFrameName(
            noclipOn ? "GJ_checkOn_001.png" : "GJ_checkOff_001.png"
        );
        if (!iconSpr) {
            iconSpr = CCSprite::create("GJ_button_01.png");
        }
        if (iconSpr) {
            iconSpr->setScale(0.75f);
        }

        auto circleBg = CCSprite::create("GJ_button_01.png");
        if (!circleBg) {
            circleBg = CCSprite::createWithSpriteFrameName("GJ_button_01.png");
        }

        if (circleBg) {
            circleBg->setColor(noclipOn ? ccColor3B{ 80, 235, 120 } : ccColor3B{ 210, 210, 210 });
            if (iconSpr) {
                auto sz = circleBg->getContentSize();
                iconSpr->setPosition({ sz.width / 2.f, sz.height / 2.f });
                circleBg->addChild(iconSpr, 5);
            }
            return circleBg;
        }

        return iconSpr;
    }

    void refreshNoclipVisual() {
        if (!m_fields->m_noclipBtn) return;
        auto* newVis = makeCircleButtonVisual(g_noclipEnabled);
        if (newVis) {
            m_fields->m_noclipBtn->setNormalImage(newVis);
        }
    }

    void customSetup() {
        PauseLayer::customSetup();

        auto winSize = CCDirector::get()->getWinSize();

        auto* vis = makeCircleButtonVisual(g_noclipEnabled);
        auto* btn = CCMenuItemExt::createSpriteExtra(vis, [this](CCMenuItemSpriteExtra*) {
            g_noclipEnabled = !g_noclipEnabled;
            this->refreshNoclipVisual();
            FLAlertLayer::create(
                "Noclip",
                g_noclipEnabled ? "Noclip ON (No death)" : "Noclip OFF (Normal clip)",
                "OK"
            )->show();
        });
        btn->setID("noclip-circle-btn");
        m_fields->m_noclipBtn = btn;

        auto* menu = CCMenu::create();
        menu->setID("noclip-circle-menu");
        m_fields->m_noclipMenu = menu;

        // Place right beside the replay button if found, otherwise near the right action row
        CCPoint targetPos = { winSize.width * 0.72f, winSize.height / 2.f - 25.f };
        if (auto* replayNode = findReplayNode(this)) {
            if (auto* replayParent = replayNode->getParent()) {
                auto worldPt = replayParent->convertToWorldSpace(replayNode->getPosition());
                float spacing = (replayNode->getContentSize().width * replayNode->getScaleX()) * 0.5f + 34.f;
                targetPos = { worldPt.x + spacing, worldPt.y };
            }
        }

        menu->setPosition(targetPos);
        btn->setPosition({ 0.f, 0.f });
        menu->addChild(btn);
        this->addChild(menu, 30);
    }
};
    
