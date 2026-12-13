// Renders the OneLib window offscreen to a PNG (for visual checks).
//   OneLibSnapshot out.png <library folder> [--edit] [--set | --plan] [preset name] [second preset name]
#include "../Source/MainComponent.h"

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
    if (argc < 3) return 1;
    juce::StringArray names (argv + 3, argc - 3);
    const bool edit = names.contains ("--edit");
    names.removeString ("--edit");
    const bool set = names.contains ("--set");           // first Performance Set
    names.removeString ("--set");
    const bool plan = names.contains ("--plan");         // new sets, made in the library given
    names.removeString ("--plan");

    const auto cwd = juce::File::getCurrentWorkingDirectory();
    Library library (cwd.getChildFile (argv[2]));
    MainComponent window (library);
    if (set) window.showSet (0);
    if (plan) window.makePlan();
    if (! names.isEmpty()) window.select (names);
    if (edit) window.beginEdit();
    juce::MessageManager::getInstance()->runDispatchLoopUntil (150);

    const auto out = cwd.getChildFile (argv[1]);
    out.deleteFile();
    juce::FileOutputStream os (out);
    return juce::PNGImageFormat().writeImageToStream (window.createComponentSnapshot (window.getLocalBounds()), os) ? 0 : 1;
}
