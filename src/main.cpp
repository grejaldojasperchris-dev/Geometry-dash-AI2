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

            if (auto* found = findReplayNode(child)) {
                return found;
            }
        }
        return nullptr;
    }

    CCSprite* createCircularNoclipSprite(bool enabled) {
        auto* bg = CCSprite::create("GJ_button_01.png");
        if (!bg) {
            bg = CCSprite::createWithSpriteFrameName("GJ_button_01.png");
        }
        if (!bg) {
            return nullptr;
        }

        bg->setColor(enabled ? ccColor3B{ 90, 235, 125 } : ccColor3B{ 205, 205, 205 });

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

class $modify(NoclipPlayLayer, PlayLayer) {
    void destroyPlayer(PlayerObject* player, GameObject* object) {
        if (g_noclipEnabled) {
            return;
        }
        PlayLayer::destroyPlayer(player, object);
    }
};

class $modify(NoclipPauseLayer, PauseLayer) {
    struct Fields {
        CCMenu* m_noclipMenu = nullptr;
        CCPoint m_targetPos{ 0.f, 0.f };
    };

    void rebuildNoclipButton() {
        if (!m_fields->m_noclipMenu) return;

        m_fields->m_noclipMenu->removeAllChildren();

        auto* spr = createCircularNoclipSprite(g_noclipEnabled);
        if (!spr) return;

        auto* btn = CCMenuItemExt::createSpriteExtra(spr, [this](CCMenuItemSpriteExtra*) {
            g_noclipEnabled = !g_noclipEnabled;
            this->rebuildNoclipButton();
        });
        if (!btn) return;

        btn->setID("noclip-circle-btn");
        btn->setPosition(CCPoint{ 0.f, 0.f });
        m_fields->m_noclipMenu->addChild(btn);
    }

    void customSetup() {
        PauseLayer::customSetup();

        auto winSize = CCDirector::get()->getWinSize();
        CCPoint pos{ winSize.width * 0.72f, winSize.height * 0.5f - 25.f };

        if (auto* replayNode = findReplayNode(this)) {
            if (auto* replayParent = replayNode->getParent()) {
                auto worldPt = replayParent->convertToWorldSpace(replayNode->getPosition());
                float replayHalfW = (replayNode->getContentSize().width * replayNode->getScaleX()) * 0.5f;
                pos = CCPoint{ worldPt.x + replayHalfW + 34.f, worldPt.y };
            }
        }

        m_fields->m_targetPos = pos;

        auto* menu = CCMenu::create();
        menu->setID("noclip-circle-menu");
        menu->setPosition(m_fields->m_targetPos);
        this->addChild(menu, 30);
        m_fields->m_noclipMenu = menu;

        this->rebuildNoclipButton();
    }
};
