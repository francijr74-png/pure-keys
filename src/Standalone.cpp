#include <juce_audio_utils/juce_audio_utils.h>
#include <juce_gui_extra/juce_gui_extra.h>
#include <juce_audio_plugin_client/Standalone/juce_StandaloneFilterWindow.h>
#include "MidiAutoConnect.h"
#include <functional>
#if JUCE_IOS
#include "Bank.h"
#include <future>
#endif

// Defined in the shared instrument. Only requests an atomic panic; audio
// engine and effects are reset at the start of the next render block.
void pureKeysMidiDisconnected(juce::AudioProcessor*) noexcept;
void pureKeysConfigureAudioSettings(juce::AudioProcessor*,std::function<void()>);

namespace {
using namespace juce;
class PureKeysStandalone final : public JUCEApplication, private Timer {
    ApplicationProperties properties;
    std::unique_ptr<StandaloneFilterWindow> window;
    std::unique_ptr<StandalonePluginHolder> headless;
    pure::MidiAutoConnect devices;
    StandalonePluginHolder* holder() const {
        return window ? window->getPluginHolder() : headless.get();
    }

    std::unique_ptr<StandalonePluginHolder> makeHolder() {
        // Use our own immediate scan plus hot-plug policy, not the stock timer.
        return std::make_unique<StandalonePluginHolder>(properties.getUserSettings(),
            false,String{},nullptr,Array<StandalonePluginHolder::PluginInOuts>{},false);
    }

   #if JUCE_IOS
    // Keep the decoded banks alive until the processor acquires the weak cache.
    using Banks=std::array<std::shared_ptr<const pure::Bank>,3>;
    std::future<Banks> loading;
    Label splash;
    void suspended() override {
        if(auto* h=holder()) h->savePluginState();
        properties.saveIfNeeded();
    }
   #endif
    void timerCallback() override {
       #if JUCE_IOS
        if(loading.valid()) {
            if(loading.wait_for(std::chrono::seconds(0))!=std::future_status::ready) return;
            auto banks=loading.get();
            startInstrument();
            splash.removeFromDesktop();
            return;
        }
       #endif
        auto* h=holder();
        if(!h)return;
        auto& manager=h->deviceManager;
        const auto available=MidiInput::getAvailableDevices();
        std::vector<std::string> ids;
        ids.reserve(size_t(available.size()));
        for(const auto& input:available) ids.push_back(input.identifier.toStdString());
        bool unplugged=false;
        devices.scan(ids,[&](const std::string& id){
            manager.setMidiInputDeviceEnabled(String::fromUTF8(id.c_str()),true);
        },[&](const std::string& id){
            manager.setMidiInputDeviceEnabled(String::fromUTF8(id.c_str()),false);
            unplugged=true;
        });
        if(unplugged) pureKeysMidiDisconnected(h->processor.get());
        if(window) {
            int enabled=0;
            String name;
            for(const auto& input:available) {
                if(manager.isMidiInputDeviceEnabled(input.identifier)){
                    ++enabled;name=input.name;
                }
            }
            const String status=enabled==0 ? "No MIDI input" :
                enabled==1 ? "MIDI: "+name : "MIDI: "+String(enabled)+" inputs";
            const auto* output=manager.getCurrentAudioDevice();
            const auto title=getApplicationName()+"  |  "+status+"  |  Output: "+(output?output->getName():String("None"));
            if(window->getName()!=title)window->setName(title);
        }
    }
public:
    PureKeysStandalone() {
        PropertiesFile::Options options;
        options.applicationName=JucePlugin_Name;
        options.filenameSuffix=".settings";
        options.osxLibrarySubFolder="Application Support";
       #if JUCE_LINUX || JUCE_BSD
        options.folderName="~/.config";
       #endif
        properties.setStorageParameters(options);
    }
    const String getApplicationName() override {return JucePlugin_Name;}
    const String getApplicationVersion() override {return JucePlugin_VersionString;}
    bool moreThanOneInstanceAllowed() override {return true;}
    void anotherInstanceStarted(const String&) override {}
    void initialise(const String&) override {
       #if JUCE_IOS
        splash.setText("P U R E   K E Y S     /     Loading instruments...",dontSendNotification);
        splash.setJustificationType(Justification::centred);
        splash.setColour(Label::backgroundColourId,Colour(0xff171719));
        splash.setColour(Label::textColourId,Colour(0xffedca91));
        splash.setBounds(Desktop::getInstance().getDisplays().getTotalBounds(true));
        splash.addToDesktop(0);
        splash.setVisible(true);
        loading=std::async(std::launch::async,[]{
            const auto docs=File::getSpecialLocation(File::userDocumentsDirectory);
            const auto instructions=docs.getChildFile("Library instructions.txt");
            if(!instructions.exists()) instructions.replaceWithText(
                "Copy Samples, Pure Strings and Pure Upright folders here. Reopen Pure Keys after copying.");
            return Banks{pure::library(),pure::library(true),pure::library(false,true)};
        });
        startTimer(100);
       #else
        startInstrument();
       #endif
    }
    void startInstrument() {
        if(Desktop::getInstance().getDisplays().displays.isEmpty())
            headless=makeHolder();
        else {
            window=std::make_unique<StandaloneFilterWindow>(getApplicationName(),
                LookAndFeel::getDefaultLookAndFeel().findColour(ResizableWindow::backgroundColourId),
                makeHolder());
            window->setVisible(true);
        }
        if(auto* h=holder()) pureKeysConfigureAudioSettings(h->processor.get(),[this]{
            if(auto* current=holder()) current->showAudioSettingsDialog();
        });
        timerCallback(); // already attached controllers: no polling delay at startup
        startTimer(250);
    }
    void systemRequestedQuit() override {
        if(auto* h=holder())h->savePluginState();
        if(ModalComponentManager::getInstance()->cancelAllModalComponents())
            Timer::callAfterDelay(100,[]{
                if(auto* app=JUCEApplicationBase::getInstance())app->systemRequestedQuit();
            });
        else quit();
    }
    void shutdown() override {
        stopTimer();
        if(auto* h=holder())h->savePluginState();
        window.reset();
        headless.reset();
        properties.saveIfNeeded();
    }
};
}

// JUCE's standalone wrapper provides the platform entrypoint, including main.
JUCE_CREATE_APPLICATION_DEFINE(PureKeysStandalone)
