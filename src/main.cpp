#include <Geode/Geode.hpp>
#include <Geode/modify/MenuLayer.hpp>
#include <Geode/utils/web.hpp>
#include <vector>

using namespace geode::prelude;

class $modify(AiMenuLayer, MenuLayer) {
    struct Fields {
        async::TaskHolder<web::WebResponse> m_reqTask;
    };

    bool init() {
        if (!MenuLayer::init()) {
            return false;
        }

        auto btnSprite = CCSprite::createWithSpriteFrameName("GJ_chatBtn_001.png");
        if (!btnSprite) {
            btnSprite = CCSprite::create("GJ_button_01.png");
        }

        auto btn = CCMenuItemSpriteExtra::create(
            btnSprite,
            this,
            menu_selector(AiMenuLayer::onAskAi)
        );
        btn->setID("ask-ai-btn"_spr);

        if (auto bottomMenu = this->getChildByID("bottom-menu")) {
            bottomMenu->addChild(btn);
            bottomMenu->updateLayout();
        }

        return true;
    }

    void onAskAi(CCObject*) {
        std::vector<matjson::Value> messages;
        messages.push_back(matjson::makeObject({
            {"role", "user"},
            {"content", "Hello from Geometry Dash!"}
        }));

        matjson::Value payload = matjson::makeObject({
            {"model", "openai/gpt-oss-120b"},
            {"messages", messages}
        });

        auto req = web::WebRequest();
        req.header("Content-Type", "application/json");
        req.bodyJSON(payload);

        m_fields->m_reqTask.spawn(
            req.post("https://aisenderoblox.grejaldojasperchris-dev.workers.dev"),
            [](web::WebResponse res) {
                if (res.ok()) {
                    auto text = res.string().unwrapOr("No response text");
                    log::info("AI response: {}", text);
                    FLAlertLayer::create("AI Chat", text, "OK")->show();
                } else {
                    log::warn("AI request failed with status {}", res.code());
                    FLAlertLayer::create("AI Error", fmt::format("HTTP {}", res.code()), "OK")->show();
                }
            }
        );
    }
};
