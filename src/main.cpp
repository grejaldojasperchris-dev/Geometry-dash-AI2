#include <Geode/Geode.hpp>
#include <Geode/modify/MenuLayer.hpp>
#include <Geode/modify/PlayLayer.hpp>
#include <Geode/utils/web.hpp>
#include <Geode/utils/async.hpp>
#include <matjson.hpp>
#include <string>
#include <vector>

using namespace geode::prelude;

namespace {
    bool g_practiceModeToggle = false;
    static constexpr const char* WORKER_URL = "https://aisenderoblox.grejaldojasperchris-dev.workers.dev";
}

class $modify(ExecutorMenuLayer, MenuLayer) {
    struct Fields {
        geode::TextInput* m_scriptInput = nullptr;
        async::TaskHolder<web::WebResponse> m_webListener;
    };

    void runScriptInput(std::string const& raw) {
        std::string cmd = utils::string::trim(raw);
        if (cmd.empty()) {
            FLAlertLayer::create("Executor", "Type a command or prompt first.", "OK")->show();
            return;
        }

        if (cmd == "popup") {
            FLAlertLayer::create("Activate Script", "Script activated from text box!", "OK")->show();
            return;
        }

        if (cmd.rfind("popup ", 0) == 0) {
            FLAlertLayer::create("Script Output", cmd.substr(6), "OK")->show();
            return;
        }

        if (cmd == "practice") {
            g_practiceModeToggle = !g_practiceModeToggle;
            if (auto* play = PlayLayer::get()) {
                play->togglePracticeMode(g_practiceModeToggle);
                FLAlertLayer::create(
                    "Activate Script",
                    g_practiceModeToggle ? "Practice mode ON." : "Practice mode OFF.",
                    "OK"
                )->show();
            } else {
                FLAlertLayer::create(
                    "Activate Script",
                    g_practiceModeToggle ? "Practice queued for next level (ON)." : "Practice queued for next level (OFF).",
                    "OK"
                )->show();
            }
            return;
        }

        matjson::Value body = matjson::Value::object();
        body.set("model", "openai/gpt-oss-120b");
        body.set("prompt", cmd);

        std::vector<matjson::Value> messages;
        matjson::Value userMsg = matjson::Value::object();
        userMsg.set("role", "user");
        userMsg.set("content", cmd);
        messages.push_back(userMsg);
        body.set("messages", messages);

        auto req = web::WebRequest();
        req.header("Content-Type", "application/json");
        req.bodyJSON(body);

        m_fields->m_webListener.spawn(
            req.post(WORKER_URL),
            [](web::WebResponse res) {
                if (res.ok()) {
                    auto strRes = res.getString();
                    FLAlertLayer::create(
                        "Response",
                        strRes.unwrapOr("OK (empty response)"),
                        "OK"
                    )->show();
                } else {
                    FLAlertLayer::create(
                        "HTTP Error",
                        fmt::format("HTTP {} - {}", res.code(), res.errorMessage()),
                        "OK"
                    )->show();
                }
            }
        );
    }

    bool init() {
        if (!MenuLayer::init()) {
            return false;
        }

        auto winSize = CCDirector::get()->getWinSize();

        auto input = geode::TextInput::create(220.f, "Enter script command...");
        input->setPosition({ winSize.width / 2.f, winSize.height - 55.f });
        input->setID("script-input-box");
        this->addChild(input, 10);
        m_fields->m_scriptInput = input;

        auto btnSpr = ButtonSprite::create("Activate Script");
        auto btn = CCMenuItemExt::createSpriteExtra(btnSpr, [this](CCMenuItemSpriteExtra*) {
            std::string text = m_fields->m_scriptInput ? m_fields->m_scriptInput->getString() : "";
            this->runScriptInput(text);
        });
        btn->setID("activate-script-btn");

        auto menu = CCMenu::create();
        menu->setPosition({ winSize.width / 2.f, winSize.height - 95.f });
        menu->addChild(btn);
        this->addChild(menu, 10);

        return true;
    }
};
