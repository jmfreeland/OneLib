#include "MidiOut.h"

MidiOut::MidiOut (juce::File settings) : file (std::move (settings))
{
    const auto v = juce::JSON::parse (file);
    if (v.isObject())
    {
        everChosen = true;
        port = { v["portId"].toString(), v["portName"].toString() };
        midiChannel = juce::jlimit (1, 16, (int) v.getProperty ("channel", 1));
    }
    connect();
    watcher = juce::MidiDeviceListConnection::make ([this] { connect(); if (onPortsChanged) onPortsChanged(); });
}

MidiOut::~MidiOut() = default;

std::vector<MidiOut::Port> MidiOut::ports() const
{
    std::vector<Port> out;
    for (const auto& d : juce::MidiOutput::getAvailableDevices()) out.push_back ({ d.identifier, d.name });
    return out;
}

void MidiOut::connect()
{
    const auto available = ports();
    const auto find = [&] (auto&& matches) { return std::find_if (available.begin(), available.end(), matches); };
    if (! everChosen)                                    // until told otherwise, use a Moog One if there is one
    {
        const auto it = find ([] (const Port& p) { return p.name.containsIgnoreCase ("moog one"); });
        port = it != available.end() ? *it : Port();
    }
    auto it = find ([this] (const Port& p) { return p.id == port.id; });
    if (it == available.end()) it = find ([this] (const Port& p) { return p.name == port.name; });   // ids can change when replugged
    if (port.id.isEmpty() || it == available.end()) { output.reset(); return; }
    if (output != nullptr && output->getIdentifier() == it->id) return;
    port = *it;
    output.reset();
    output = juce::MidiOutput::openDevice (port.id);
}

void MidiOut::choose (const Port& p)
{
    stopTimer();
    everChosen = true;
    port = p;
    connect();
    save();
}

void MidiOut::setChannel (int c)
{
    midiChannel = juce::jlimit (1, 16, c);
    everChosen = true;
    save();
}

void MidiOut::save() const
{
    auto* o = new juce::DynamicObject();
    const juce::var v (o);
    o->setProperty ("portId", port.id);
    o->setProperty ("portName", port.name);
    o->setProperty ("channel", midiChannel);
    file.replaceWithText (juce::JSON::toString (v));
}

void MidiOut::callUp (int slot)
{
    if (! juce::isPositiveAndBelow (slot, 64)) return;
    pending = slot;
    startTimer (100);
}

void MidiOut::timerCallback()
{
    stopTimer();
    if (output != nullptr) output->sendMessageNow (juce::MidiMessage::programChange (midiChannel, pending));
    if (onSent) onSent (pending, output != nullptr);
}

// Bank Select picks the Performance Set on the One (firmware 1.8.2), and the Program Change that follows takes effect in it.
bool MidiOut::selectSet (int setNumber)
{
    if (output == nullptr || ! juce::isPositiveAndBelow (setNumber - 1, 128)) return false;
    stopTimer();
    output->sendMessageNow (juce::MidiMessage::controllerEvent (midiChannel, 0, 0));
    output->sendMessageNow (juce::MidiMessage::controllerEvent (midiChannel, 32, setNumber - 1));
    output->sendMessageNow (juce::MidiMessage::programChange (midiChannel, 0));
    return true;
}
