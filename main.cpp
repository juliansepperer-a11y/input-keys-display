#include <Geode/Geode.hpp>
#include <Geode/modify/GJBaseGameLayer.hpp>
#include <Geode/modify/PlayLayer.hpp>

using namespace geode::prelude;

// Slots pro Panel: 0 = Links, 1 = Sprung, 2 = Rechts
class InputDisplay : public CCNode {
public:
    inline static InputDisplay* instance = nullptr;

    struct Key {
        bool down = false;
        float held = 0.f;
        float height = 0.f; // 0..1
        float alpha = 0.f;  // 0..1
    };

    struct Panel {
        CCNode* root = nullptr;
        CCDrawNode* draw = nullptr;
        CCLabelBMFont* labels[3] = {nullptr, nullptr, nullptr};
        std::string lastText[3];
        Key keys[3];
    };

    Panel m_panels[2]; // 0 = Spieler 1, 1 = Spieler 2

    static constexpr float CAP = 34.f;
    static constexpr float GAP = 6.f;
    static constexpr float BAR_MAX = 70.f;
    static constexpr float BAR_OFFSET = 4.f;

    static InputDisplay* create() {
        auto ret = new InputDisplay();
        if (ret && ret->init()) {
            ret->autorelease();
            return ret;
        }
        delete ret;
        return nullptr;
    }

    bool init() override {
        if (!CCNode::init()) return false;
        instance = this;
        for (auto& p : m_panels) {
            p.root = CCNode::create();
            p.draw = CCDrawNode::create();
            p.root->addChild(p.draw, 0);
            for (int i = 0; i < 3; i++) {
                p.labels[i] = CCLabelBMFont::create("", "bigFont.fnt");
                p.root->addChild(p.labels[i], 1);
            }
            this->addChild(p.root);
        }
        this->scheduleUpdate();
        return true;
    }

    ~InputDisplay() override {
        if (instance == this) instance = nullptr;
    }

    void releaseAll() {
        for (auto& p : m_panels)
            for (auto& k : p.keys) k = Key();
    }

    void onButton(bool down, int button, bool isPlayer1) {
        int slot = button == 1 ? 1 : (button == 2 ? 0 : (button == 3 ? 2 : -1));
        if (slot < 0) return;
        auto& k = m_panels[isPlayer1 ? 0 : 1].keys[slot];
        if (down && !k.down) {
            k.held = 0.f;
            k.height = 0.f;
        }
        k.down = down;
        if (down) k.alpha = 1.f;
    }

    static void parseAnchor(std::string const& s, bool& left, bool& right, bool& top, bool& bottom) {
        left = s.find("Links") != std::string::npos;
        right = s.find("Rechts") != std::string::npos;
        top = s.find("Oben") != std::string::npos;
        bottom = s.find("Unten") != std::string::npos;
    }

    void updatePanel(int idx, bool show, bool platformer, float dt, float riseT, float fadeT) {
        auto& p = m_panels[idx];
        p.root->setVisible(show);
        if (!show) return;

        std::string pre = idx == 0 ? "p1-" : "p2-";
        auto mod = Mod::get();

        // Bars aktualisieren
        for (auto& k : p.keys) {
            if (k.down) {
                k.held += dt;
                k.height = std::min(k.held / riseT, 1.f);
                k.alpha = 1.f;
            } else if (k.height > 0.f) {
                k.alpha -= dt / fadeT;
                if (k.alpha <= 0.f) k = Key();
            }
        }

        std::vector<int> slots = platformer ? std::vector<int>{0, 1, 2} : std::vector<int>{1};
        static const char* names[3] = {"left", "jump", "right"};

        p.draw->clear();
        for (int i = 0; i < 3; i++) p.labels[i]->setVisible(false);

        int col = 0;
        for (int s : slots) {
            auto& k = p.keys[s];
            float x = col * (CAP + GAP);

            // Taste
            ccColor4F fill = k.down ? ccColor4F{0.3f, 0.9f, 0.4f, 0.85f} : ccColor4F{0.08f, 0.08f, 0.08f, 0.6f};
            ccColor4F border = {1.f, 1.f, 1.f, 0.9f};
            p.draw->drawRect({x, 0}, {x + CAP, CAP}, fill, 1.5f, border);

            // Balken
            if (k.height > 0.f) {
                float h = k.height * BAR_MAX;
                float y0 = CAP + BAR_OFFSET;
                p.draw->drawRect(
                    {x, y0}, {x + CAP, y0 + h},
                    {0.3f, 0.9f, 0.4f, 0.85f * k.alpha}, 0.f, {0, 0, 0, 0}
                );
            }

            // Beschriftung
            auto text = mod->getSettingValue<std::string>(pre + names[s] + "-label");
            auto label = p.labels[s];
            if (text != p.lastText[s]) {
                label->setString(text.c_str());
                p.lastText[s] = text;
            }
            label->setVisible(true);
            label->setScale(1.f);
            float maxW = CAP - 6.f;
            float sc = 0.45f;
            if (label->getContentSize().width * sc > maxW)
                sc = maxW / label->getContentSize().width;
            label->setScale(sc);
            label->setPosition({x + CAP / 2, CAP / 2});
            col++;
        }

        // Position / Skalierung
        float scale = static_cast<float>(mod->getSettingValue<double>(pre + "scale"));
        float opacity = static_cast<float>(mod->getSettingValue<double>("opacity"));
        float offX = static_cast<float>(mod->getSettingValue<double>(pre + "offset-x"));
        float offY = static_cast<float>(mod->getSettingValue<double>(pre + "offset-y"));
        auto anchor = mod->getSettingValue<std::string>(pre + "position");

        float pw = (col * CAP + (col - 1) * GAP) * scale;
        float ph = (CAP + BAR_OFFSET + BAR_MAX) * scale;
        auto win = CCDirector::get()->getWinSize();
        float margin = 10.f;

        bool l, r, t, b;
        parseAnchor(anchor, l, r, t, b);
        float x = l ? margin : (r ? win.width - pw - margin : (win.width - pw) / 2);
        float y = b ? margin : (t ? win.height - ph - margin : (win.height - ph) / 2);

        p.root->setScale(scale);
        p.root->setPosition({x + offX, y + offY});
        p.root->setCascadeOpacityEnabled(true);
        p.root->setOpacity(static_cast<GLubyte>(opacity * 255));
        // CCDrawNode ignoriert Node-Opacity -> Alpha steckt in den Farben
        for (int i = 0; i < 3; i++) p.labels[i]->setOpacity(static_cast<GLubyte>(opacity * 255));
    }

    void update(float dt) override {
        auto pl = PlayLayer::get();
        auto mod = Mod::get();
        if (!pl || !mod->getSettingValue<bool>("enabled")) {
            this->setVisible(false);
            return;
        }
        this->setVisible(true);

        bool platformer = pl->m_level->isPlatformer();
        bool two = pl->m_levelSettings->m_twoPlayerMode && pl->m_gameState.m_isDualMode;
        float riseT = std::max(0.05f, static_cast<float>(mod->getSettingValue<double>("rise-time")));
        float fadeT = std::max(0.05f, static_cast<float>(mod->getSettingValue<double>("fade-time")));

        updatePanel(0, true, platformer, dt, riseT, fadeT);
        updatePanel(1, two, platformer, dt, riseT, fadeT);
    }
};

class $modify(InputBaseGameLayer, GJBaseGameLayer) {
    void handleButton(bool down, int button, bool isPlayer1) {
        GJBaseGameLayer::handleButton(down, button, isPlayer1);
        if (InputDisplay::instance && typeinfo_cast<PlayLayer*>(this)) {
            InputDisplay::instance->onButton(down, button, isPlayer1);
        }
    }
};

class $modify(InputPlayLayer, PlayLayer) {
    void setupHasCompleted() {
        PlayLayer::setupHasCompleted();
        if (auto d = InputDisplay::create()) {
            d->setID("input-display"_spr);
            m_uiLayer->addChild(d, 100);
        }
    }

    void resetLevel() {
        PlayLayer::resetLevel();
        if (InputDisplay::instance) InputDisplay::instance->releaseAll();
    }
};
