#include <Geode/Geode.hpp>
#include <Geode/modify/PauseLayer.hpp>
#include <Geode/modify/PlayLayer.hpp>

using namespace geode::prelude;

namespace {
    bool g_noclipEnabled = false;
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
        ButtonSprite* m_noclipSpr = nullptr;
    };

    void updateNoclipButtonVisual() {
        if (!m_fields->m_noclipSpr) {
            return;
        }
        // Recreate label text to reflect ON / OFF state clearly
        auto label = g_noclipEnabled ? "Noclip: ON" : "Noclip: OFF";
        m_fields->m_noclipSpr->setString(label);
    }

    void customSetup() {
        PauseLayer::customSetup();

        auto winSize = CCDirector::get()->getWinSize();

        auto spr = ButtonSprite::create(g_noclipEnabled ? "Noclip: ON" : "Noclip: OFF");
        spr->setScale(0.75f);
        m_fields->m_noclipSpr = spr;

        auto btn = CCMenuItemExt::createSpriteExtra(spr, [this](CCMenuItemSpriteExtra*) {
            g_noclipEnabled = !g_noclipEnabled;
            this->updateNoclipButtonVisual();
        });
        btn->setID("noclip-pause-toggle-btn");
        m_fields->m_noclipBtn = btn;

        auto menu = CCMenu::create();
        menu->setPosition({ winSize.width - 90.f, winSize.height - 45.f });
        menu->addChild(btn);
        this->addChild(menu, 25);
    }
};
