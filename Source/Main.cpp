#include "MainComponent.h"

class OneLibApp : public juce::JUCEApplication
{
public:
    const juce::String getApplicationName() override    { return JUCE_APPLICATION_NAME_STRING; }
    const juce::String getApplicationVersion() override { return JUCE_APPLICATION_VERSION_STRING; }
    bool moreThanOneInstanceAllowed() override          { return false; }   // one writer for the library

    void initialise (const juce::String&) override
    {
        try { library = std::make_unique<Library>(); }
        catch (const std::exception& e)
        {
            failure = juce::AlertWindow::showScopedAsync (
                juce::MessageBoxOptions().withIconType (juce::MessageBoxIconType::WarningIcon)
                    .withTitle ("OneLib can't open its library").withMessage (e.what()).withButton ("Quit"),
                [] (int) { quit(); });
            return;
        }
        window = std::make_unique<Window> (getApplicationName(), *library);
    }

    void shutdown() override { window.reset(); library.reset(); }
    void systemRequestedQuit() override { quit(); }

private:
    struct Window : juce::DocumentWindow
    {
        Window (const juce::String& name, Library& lib) : DocumentWindow (name, juce::Colour (0xff1a1817), allButtons)
        {
            setUsingNativeTitleBar (true);
            setContentOwned (new MainComponent (lib), true);
            setResizable (true, false);
            setResizeLimits (980, 520, 10000, 10000);
            centreWithSize (getWidth(), getHeight());
            setVisible (true);
        }
        void closeButtonPressed() override { juce::JUCEApplication::getInstance()->systemRequestedQuit(); }
    };

    std::unique_ptr<Library> library;
    std::unique_ptr<Window> window;
    juce::ScopedMessageBox failure;
};

START_JUCE_APPLICATION (OneLibApp)
