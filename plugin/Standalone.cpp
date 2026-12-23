// The standalone app in an ordinary Mac window: JUCE's own title bar is replaced
// by the system's, and its Options button by a menu.
#include "Language.h"
#include <juce_audio_plugin_client/juce_audio_plugin_client.h>
#include <juce_audio_utils/juce_audio_utils.h>
#include <juce_audio_plugin_client/Standalone/juce_StandaloneFilterWindow.h>

class SnakebiteWindow final : public juce::StandaloneFilterWindow {
public:
    using StandaloneFilterWindow::StandaloneFilterWindow;
    void useSystemTitleBar() {
        for (auto* c : getChildren())
            if (auto* b = dynamic_cast<juce::TextButton*>(c))
                b->setVisible(false); // "Options"
        // the window keeps its outer size when the bar changes: give the content its own back
        const auto at = getPosition();
        const int w = getContentComponent()->getWidth(), h = getContentComponent()->getHeight();
        setUsingNativeTitleBar(true);
        setContentComponentSize(w, h);
        setTopLeftPosition(at);
    }
};

// JUCE's own dialogs, for the audio settings window.
static const char* const kItalian = R"text(language: Italian
countries: it

"Audio/MIDI Settings" = "Impostazioni audio"
"Audio device type:" = "Tipo di dispositivo:"
"Device:" = "Dispositivo:"
"Input:" = "Ingresso:"
"Output:" = "Uscita:"
"Active input channels:" = "Canali di ingresso attivi:"
"Active output channels:" = "Canali di uscita attivi:"
"Sample rate:" = "Frequenza di campionamento:"
"Audio buffer size:" = "Dimensione del buffer:"
"Active MIDI inputs:" = "Ingressi MIDI attivi:"
"MIDI Output:" = "Uscita MIDI:"
"No MIDI inputs available" = "Nessun ingresso MIDI disponibile"
"(no audio input channels found)" = "(nessun canale di ingresso)"
"(no audio output channels found)" = "(nessun canale di uscita)"
"Error when trying to open audio device!" = "Impossibile aprire il dispositivo audio"
"Show advanced settings..." = "Impostazioni avanzate..."
"Control Panel" = "Pannello di controllo"
"Reset Device" = "Reimposta dispositivo"
"Plays a test tone" = "Riproduce un tono di prova"
"Test" = "Prova"
"none" = "nessuno"
"Audio/MIDI Settings..." = "Impostazioni audio..."
)text";

class SnakebiteApp final : public juce::JUCEApplication, private juce::MenuBarModel {
public:
    SnakebiteApp() {
        juce::PropertiesFile::Options o; // the same file as before, so settings carry over
        o.applicationName = JucePlugin_Name;
        o.filenameSuffix = ".settings";
        o.osxLibrarySubFolder = "Application Support";
        settings.setStorageParameters(o);
    }
    const juce::String getApplicationName() override { return JucePlugin_Name; }
    const juce::String getApplicationVersion() override { return JucePlugin_VersionString; }
    bool moreThanOneInstanceAllowed() override { return true; }
    void anotherInstanceStarted(const juce::String&) override {}
    void initialise(const juce::String&) override {
        if (lang::italian())
            juce::LocalisedStrings::setCurrentMappings(
                new juce::LocalisedStrings(juce::String::fromUTF8(kItalian), false));
        window =
            std::make_unique<SnakebiteWindow>(getApplicationName(), juce::Colours::black,
                                              std::make_unique<juce::StandalonePluginHolder>(
                                                  settings.getUserSettings(), false, juce::String{}, nullptr,
                                                  juce::Array<juce::StandalonePluginHolder::PluginInOuts>{}, false));
        window->useSystemTitleBar();
        window->setVisible(true);
#if JUCE_MAC
        setMacMainMenu(this);
#endif
    }
    void shutdown() override {
#if JUCE_MAC
        setMacMainMenu(nullptr);
#endif
        window = nullptr;
        settings.saveIfNeeded();
    }
    void systemRequestedQuit() override {
        if (window != nullptr)
            window->pluginHolder->savePluginState();
        if (juce::ModalComponentManager::getInstance()->cancelAllModalComponents())
            juce::Timer::callAfterDelay(100, [] {
                if (auto* a = getInstance())
                    a->systemRequestedQuit();
            });
        else
            quit();
    }

private:
    juce::StringArray getMenuBarNames() override { return {"Audio"}; }
    juce::PopupMenu getMenuForIndex(int, const juce::String&) override {
        juce::PopupMenu m;
        m.addItem(1, Text{"Impostazioni audio...", "Audio settings..."});
        return m;
    }
    void menuItemSelected(int id, int) override {
        if (id == 1 && window != nullptr)
            window->pluginHolder->showAudioSettingsDialog();
    }
    juce::ApplicationProperties settings;
    std::unique_ptr<SnakebiteWindow> window;
};
JUCE_CREATE_APPLICATION_DEFINE(SnakebiteApp)
