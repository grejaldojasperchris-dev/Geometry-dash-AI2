#include <Geode/Geode.hpp>
#include <Geode/modify/PauseLayer.hpp>
#include <Geode/modify/PlayLayer.hpp>

#include <cmath>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

using namespace geode::prelude;
namespace fs = std::filesystem;

namespace {

struct MoveFrame {
    float time;
    float x;
    float y;
    uint8_t holding;
};

struct MovesState {
    bool recording = false;
    bool armedForFirstMove = false;
    bool playing = false;
    bool hasSavedMoves = false;

    bool replayHoldingP1 = false;

    float levelTime = 0.0f;
    float recordStartTime = 0.0f;
    float lastX = 0.0f;
    float lastY = 0.0f;
    bool hasLastPos = false;

    size_t replayIndex = 0;
    std::vector<MoveFrame> currentRecording;
    std::vector<MoveFrame> savedMoves;
};

MovesState g_state;

std::vector<fs::path> getCandidateSavePaths() {
    std::vector<fs::path> paths;

    // Primary Geode mod save directory
    auto modSaveDir = Mod::get()->getSaveDir();
    paths.push_back(modSaveDir / "moves_vault.bin");

#ifdef GEODE_IS_ANDROID
    // Best-effort external/shared backups to survive app data clears (not factory reset)
    paths.push_back(fs::path("/storage/emulated/0/Android/media/com.robtopx.geometryjump/geode_moves_vault.bin"));
    paths.push_back(fs::path("/storage/emulated/0/Download/GeodeMovesVault/moves_vault.bin"));
#endif

    return paths;
}

bool writeMovesToFile(const fs::path& filePath, const std::vector<MoveFrame>& moves) {
    std::error_code ec;
    fs::create_directories(filePath.parent_path(), ec);

    std::ofstream out(filePath, std::ios::binary | std::ios::trunc);
    if (!out.is_open()) {
        return false;
    }

    const char magic[8] = {'G', 'D', 'M', 'V', '0', '0', '1', '\0'};
    uint32_t count = static_cast<uint32_t>(moves.size());

    out.write(magic, sizeof(magic));
    out.write(reinterpret_cast<const char*>(&count), sizeof(count));
    if (!moves.empty()) {
        out.write(
            reinterpret_cast<const char*>(moves.data()),
            static_cast<std::streamsize>(moves.size() * sizeof(MoveFrame))
        );
    }
    return out.good();
}

bool readMovesFromFile(const fs::path& filePath, std::vector<MoveFrame>& outMoves) {
    std::ifstream in(filePath, std::ios::binary);
    if (!in.is_open()) {
        return false;
    }

    char magic[8] = {};
    uint32_t count = 0;
    in.read(magic, sizeof(magic));
    in.read(reinterpret_cast<char*>(&count), sizeof(count));
    if (!in.good() || std::memcmp(magic, "GDMV001", 7) != 0 || count > 2000000) {
        return false;
    }

    outMoves.resize(count);
    if (count > 0) {
        in.read(
            reinterpret_cast<char*>(outMoves.data()),
            static_cast<std::streamsize>(count * sizeof(MoveFrame))
        );
        if (!in.good()) {
            outMoves.clear();
            return false;
        }
    }
    return true;
}

void saveVaultToDisk() {
    auto paths = getCandidateSavePaths();
    for (const auto& p : paths) {
        if (writeMovesToFile(p, g_state.savedMoves)) {
            log::info("Saved {} moves to {}", g_state.savedMoves.size(), p.string());
        }
    }
    g_state.hasSavedMoves = !g_state.savedMoves.empty();
}

void loadVaultFromDisk() {
    g_state.savedMoves.clear();
    auto paths = getCandidateSavePaths();

    for (const auto& p : paths) {
        std::vector<MoveFrame> loaded;
        if (readMovesFromFile(p, loaded) && !loaded.empty()) {
            g_state.savedMoves = std::move(loaded);
            g_state.hasSavedMoves = true;
            writeMovesToFile(paths.front(), g_state.savedMoves);
            log::info("Loaded {} moves from {}", g_state.savedMoves.size(), p.string());
            return;
        }
    }
    g_state.hasSavedMoves = false;
}

void deleteVaultFromDisk() {
    g_state.savedMoves.clear();
    g_state.currentRecording.clear();
    g_state.playing = false;
    g_state.recording = false;
    g_state.armedForFirstMove = false;
    g_state.hasSavedMoves = false;
    g_state.replayHoldingP1 = false;
    g_state.replayIndex = 0;

    for (const auto& p : getCandidateSavePaths()) {
        std::error_code ec;
        fs::remove(p, ec);
    }
    log::info("Deleted saved moves vault");
}

std::string buildVaultSummaryText() {
    if (g_state.savedMoves.empty()) {
        loadVaultFromDisk();
    }

    std::string info;
    if (g_state.savedMoves.empty()) {
        info += "<cy>Saved Moves:</c> None\n";
    } else {
        const auto& first = g_state.savedMoves.front();
        const auto& last = g_state.savedMoves.back();
        const float duration = std::max(0.0f, last.time - first.time);
        info += fmt::format(
            "<cg>Frames:</c> {}\n"
            "<cg>Duration:</c> {:.2f}s\n"
            "<cg>Start:</c> ({:.1f}, {:.1f})\n"
            "<cg>End:</c> ({:.1f}, {:.1f})\n",
            g_state.savedMoves.size(),
            duration,
            first.x, first.y,
            last.x, last.y
        );
    }

    info += "\n<co>Vault Paths:</c>\n";
    auto paths = getCandidateSavePaths();
    for (size_t i = 0; i < paths.size(); ++i) {
        std::error_code ec;
        bool exists = fs::exists(paths[i], ec);
        auto size = exists ? fs::file_size(paths[i], ec) : 0;
        info += fmt::format(
            "{}. {} ({} B)\n",
            i + 1,
            exists ? "OK" : "Missing",
            size
        );
    }
    return info;
}

void setRecordingEnabled(bool enabled) {
    if (enabled) {
        g_state.playing = false;
        g_state.replayHoldingP1 = false;
        g_state.recording = true;
        g_state.armedForFirstMove = true;
        g_state.currentRecording.clear();
        g_state.hasLastPos = false;
        Notification::create("Record ON: waiting for first move...", NotificationIcon::Info)->show();
    } else {
        if (g_state.recording) {
            g_state.recording = false;
            g_state.armedForFirstMove = false;
            if (!g_state.currentRecording.empty()) {
                g_state.savedMoves = g_state.currentRecording;
                saveVaultToDisk();
                Notification::create(
                    fmt::format("Saved {} moves forever", g_state.savedMoves.size()),
                    NotificationIcon::Success
                )->show();
            } else {
                Notification::create("Record OFF (no moves captured)", NotificationIcon::Warning)->show();
            }
        }
    }
}

void setReplayEnabled(bool enabled) {
    if (enabled) {
        if (!g_state.hasSavedMoves || g_state.savedMoves.empty()) {
            loadVaultFromDisk();
        }
        if (g_state.savedMoves.empty()) {
            g_state.playing = false;
            Notification::create("No saved moves to replay", NotificationIcon::Warning)->show();
            return;
        }
        g_state.recording = false;
        g_state.armedForFirstMove = false;
        g_state.playing = true;
        g_state.replayIndex = 0;
        Notification::create("Replay ON", NotificationIcon::Success)->show();
    } else {
        g_state.playing = false;
        g_state.replayHoldingP1 = false;
        g_state.replayIndex = 0;
        Notification::create("Replay OFF", NotificationIcon::Info)->show();
    }
}

} // namespace

$execute {
    loadVaultFromDisk();
}

class $modify(MyPlayLayer, PlayLayer) {
    void resetLevel() {
        PlayLayer::resetLevel();
        g_state.levelTime = 0.0f;
        g_state.replayIndex = 0;
        g_state.hasLastPos = false;
        g_state.replayHoldingP1 = false;
        if (g_state.recording) {
            g_state.armedForFirstMove = true;
            g_state.currentRecording.clear();
        }
    }

    void destroyPlayer(PlayerObject* player, GameObject* object) {
        if (g_state.playing) {
            return;
        }
        PlayLayer::destroyPlayer(player, object);
    }

    void update(float dt) {
        PlayLayer::update(dt);

        auto* player = this->m_player1;
        if (!player) return;

        g_state.levelTime += dt;

        const float px = player->getPositionX();
        const float py = player->getPositionY();

        if (g_state.recording) {
            if (!g_state.hasLastPos) {
                g_state.lastX = px;
                g_state.lastY = py;
                g_state.hasLastPos = true;
            }

            const float movedDist = std::hypot(px - g_state.lastX, py - g_state.lastY);
            const bool verticalDelta = std::abs(py - g_state.lastY) > 0.25f;

            if (g_state.armedForFirstMove && movedDist > 0.25f) {
                g_state.armedForFirstMove = false;
                g_state.recordStartTime = g_state.levelTime;
            }

            if (!g_state.armedForFirstMove) {
                MoveFrame frame{
                    g_state.levelTime - g_state.recordStartTime,
                    px,
                    py,
                    static_cast<uint8_t>(verticalDelta ? 1 : 0)
                };
                g_state.currentRecording.push_back(frame);
            }

            g_state.lastX = px;
            g_state.lastY = py;
        }

        if (g_state.playing && !g_state.savedMoves.empty()) {
            if (g_state.replayIndex >= g_state.savedMoves.size()) {
                g_state.replayIndex = 0;
            }

            const auto& frame = g_state.savedMoves[g_state.replayIndex];
            const bool wantHold = (frame.holding != 0);

            if (wantHold && !g_state.replayHoldingP1) {
                player->pushButton(PlayerButton::Jump);
                g_state.replayHoldingP1 = true;
            } else if (!wantHold && g_state.replayHoldingP1) {
                player->releaseButton(PlayerButton::Jump);
                g_state.replayHoldingP1 = false;
            }

            player->setPosition(ccp(frame.x, frame.y));
            ++g_state.replayIndex;
        } else if (g_state.replayHoldingP1) {
            player->releaseButton(PlayerButton::Jump);
            g_state.replayHoldingP1 = false;
        }
    }
};

class $modify(MyPauseLayer, PauseLayer) {
    void customSetup() {
        PauseLayer::customSetup();

        auto winSize = CCDirector::sharedDirector()->getWinSize();
        auto menu = CCMenu::create();
        menu->setPosition({0.f, 0.f});
        menu->setID("moves-vault-menu"_spr);
        this->addChild(menu, 20);

        const float rightMargin = winSize.width - 52.f;
        const float row1Y = winSize.height - 96.f;
        const float row2Y = winSize.height - 134.f;

        // Button 1: Record ON/OFF (auto-saves to vault when turned OFF)
        auto recSprOff = ButtonSprite::create("REC OFF", "bigFont.fnt", "GJ_button_04.png", 0.45f);
        auto recSprOn  = ButtonSprite::create("REC ON",  "bigFont.fnt", "GJ_button_02.png", 0.45f);
        auto recToggle = CCMenuItemToggler::create(
            recSprOff,
            recSprOn,
            this,
            menu_selector(MyPauseLayer::onToggleRecord)
        );
        recToggle->setPosition({rightMargin - 66.f, row1Y});
        recToggle->toggle(g_state.recording);
        menu->addChild(recToggle);

        // Button 2: Replay ON/OFF (works on non-auto levels)
        auto playSprOff = ButtonSprite::create("PLAY OFF", "bigFont.fnt", "GJ_button_04.png", 0.45f);
        auto playSprOn  = ButtonSprite::create("PLAY ON",  "bigFont.fnt", "GJ_button_01.png", 0.45f);
        auto playToggle = CCMenuItemToggler::create(
            playSprOff,
            playSprOn,
            this,
            menu_selector(MyPauseLayer::onToggleReplay)
        );
        playToggle->setPosition({rightMargin + 12.f, row1Y});
        playToggle->toggle(g_state.playing);
        menu->addChild(playToggle);

        // View saved moves vault popup
        auto viewSpr = ButtonSprite::create("VIEW", "bigFont.fnt", "GJ_button_03.png", 0.45f);
        auto viewBtn = CCMenuItemSpriteExtra::create(
            viewSpr,
            this,
            menu_selector(MyPauseLayer::onViewMoves)
        );
        viewBtn->setPosition({rightMargin - 66.f, row2Y});
        menu->addChild(viewBtn);

        // Delete saved moves from vault & backups
        auto delSpr = ButtonSprite::create("DEL", "bigFont.fnt", "GJ_button_06.png", 0.45f);
        auto delBtn = CCMenuItemSpriteExtra::create(
            delSpr,
            this,
            menu_selector(MyPauseLayer::onDeleteMoves)
        );
        delBtn->setPosition({rightMargin + 12.f, row2Y});
        menu->addChild(delBtn);
    }

    void onToggleRecord(CCObject* sender) {
        auto* toggler = static_cast<CCMenuItemToggler*>(sender);
        bool nextState = !toggler->isToggled();
        setRecordingEnabled(nextState);
    }

    void onToggleReplay(CCObject* sender) {
        auto* toggler = static_cast<CCMenuItemToggler*>(sender);
        bool nextState = !toggler->isToggled();
        setReplayEnabled(nextState);
    }

    void onViewMoves(CCObject*) {
        auto summary = buildVaultSummaryText();
        FLAlertLayer::create("Saved Moves Vault", summary, "OK")->show();
    }

    void onDeleteMoves(CCObject*) {
        deleteVaultFromDisk();
        Notification::create("Saved moves deleted", NotificationIcon::Success)->show();
    }
};
