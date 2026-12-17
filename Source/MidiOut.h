// Calls up presets on the Moog One. Program Change 0-63 picks a slot, A1 to H8, of whichever
// Performance Set is loaded on the One. Nothing stored on the One is changed, and it sends no reply.
#pragma once
#include <juce_audio_devices/juce_audio_devices.h>

class MidiOut : private juce::Timer
{
public:
    explicit MidiOut (juce::File settings);              // remembers the port and channel
    ~MidiOut() override;

    struct Port { juce::String id, name; };
    std::vector<Port> ports() const;
    const Port& chosen() const { return port; }          // empty id: off
    bool connected() const { return output != nullptr; }
    int channel() const { return midiChannel; }
    void choose (const Port&);
    void setChannel (int);

    void callUp (int slot);                              // waits a moment, so skimming only sends the last one
    bool selectSet (int setNumber);                      // Bank Select MSB 0, LSB set-1, then Program Change 0: loads that Performance Set
    std::function<void (int slot, bool sent)> onSent;
    std::function<void()> onPortsChanged;

private:
    void timerCallback() override;
    void connect();
    void save() const;

    juce::File file;
    Port port;
    int midiChannel = 1, pending = -1;
    bool everChosen = false;
    std::unique_ptr<juce::MidiOutput> output;
    juce::MidiDeviceListConnection watcher;
};
