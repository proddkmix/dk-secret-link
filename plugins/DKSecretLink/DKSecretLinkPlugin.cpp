// DK Secret Link 愛 - casca VST3: sem audio (silencio), toda a magica fica na UI + motor externo
#include "DistrhoPlugin.hpp"
#include <cstring>

START_NAMESPACE_DISTRHO

class DKSecretLinkPlugin : public Plugin
{
public:
    DKSecretLinkPlugin() : Plugin(0, 0, 0) // 0 parametros, 0 programas, 0 estados
    {
    }

protected:
    const char* getLabel() const override { return "dk_secret_link"; }
    const char* getDescription() const override {
        return "Cola o link do YouTube, baixa o audio em WAV e arrasta pra playlist. DKmixx.";
    }
    const char* getMaker() const override { return "DKmixx"; }
    const char* getHomePage() const override { return "https://www.instagram.com/proddkmix"; }
    const char* getLicense() const override { return "ISC"; }
    uint32_t getVersion() const override { return d_version(1, 0, 2); }
    int64_t getUniqueId() const override { return d_cconst('D', 'K', 'S', 'L'); }

    void initAudioPort(bool input, uint32_t index, AudioPort& port) override
    {
        port.groupId = kPortGroupStereo;
        Plugin::initAudioPort(input, index, port);
    }

    void run(const float**, float** outputs, uint32_t frames,
             const MidiEvent*, uint32_t) override
    {
        std::memset(outputs[0], 0, sizeof(float) * frames);
        std::memset(outputs[1], 0, sizeof(float) * frames);
    }

private:
    DISTRHO_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(DKSecretLinkPlugin)
};

Plugin* createPlugin() { return new DKSecretLinkPlugin(); }

END_NAMESPACE_DISTRHO
