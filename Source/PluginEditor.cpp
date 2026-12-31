#include "PluginEditor.h"
#include "BinaryData.h"

static const juce::Colour kPink (0xffff2fb0);
using namespace titrev;

TitReverbEditor::TitReverbEditor (TitReverbProcessor& p) : AudioProcessorEditor (&p), proc (p)
{
    setLookAndFeel (&laf);
    addAndMakeVisible (content);
    content.onPaint = [this] (juce::Graphics& g)
    {
        g.setColour (juce::Colours::white); g.setFont (juce::FontOptions (24.f, juce::Font::bold)); g.drawText ("TIT REVERB", 28, 8, 220, 32, juce::Justification::centredLeft);
        g.setColour (juce::Colour (0x22000000)); g.fillRoundedRectangle (knobArea.toFloat(), 10.f);
        g.setColour (juce::Colour (0x55ffffff)); g.drawRoundedRectangle (knobArea.toFloat().reduced (0.5f), 10.f, 1.f);
    };
    bg = juce::ImageCache::getFromMemory (BinaryData::bg_v1_jpg, BinaryData::bg_v1_jpgSize);

    // todos los mandos se crean una vez; en cada modo solo se ven los que ese modo usa
    std::set<juce::String> done;
    for (int m = 0; m < kNumModes; ++m)
        for (auto& pl : controlsForMode (m))
        {
            if (done.count (pl.id)) continue; done.insert (pl.id);
            auto k = std::make_unique<Knob>(); k->id = pl.id;
            k->s.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag); k->s.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 100, 20); k->s.setTextBoxIsEditable (true);
            k->s.setRotaryParameters (juce::degreesToRadians (225.f), juce::degreesToRadians (495.f), true);
            k->s.setColour (juce::Slider::textBoxTextColourId, juce::Colours::white); k->s.setColour (juce::Slider::textBoxBackgroundColourId, juce::Colour (0xcc101016));
            k->s.setColour (juce::Slider::textBoxOutlineColourId, juce::Colour (0x55ffffff)); k->s.setColour (juce::Slider::textBoxHighlightColourId, kPink);
            k->s.setMouseDragSensitivity (300);
            auto* par = proc.apvts.getParameter (pl.id); k->s.setDoubleClickReturnValue (true, par->convertFrom0to1 (par->getDefaultValue()));
            k->l.setText (pl.label, juce::dontSendNotification); k->l.setJustificationType (juce::Justification::centred); k->l.setFont (juce::FontOptions (13.f, juce::Font::bold)); k->l.setColour (juce::Label::textColourId, juce::Colours::white);
            content.addChildComponent (k->s); content.addChildComponent (k->l);
            k->a = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, pl.id, k->s);
            knobs.push_back (std::move (k));
        }
    for (int m = 0; m < kNumModes; ++m)
    {
        modeBtn[m].setButtonText (kModeNames[m]); modeBtn[m].setColour (juce::TextButton::textColourOffId, juce::Colours::white); modeBtn[m].setColour (juce::TextButton::textColourOnId, juce::Colours::white);
        modeBtn[m].onClick = [this, m] { proc.applyModeDefaults (m); proc.apvts.state.setProperty ("preset", "", nullptr); refreshAll(); };
        content.addAndMakeVisible (modeBtn[m]);
    }
    for (auto* b : { &prevBtn, &nextBtn, &saveBtn, &delBtn, &startBtn })
    { b->setColour (juce::TextButton::textColourOffId, juce::Colours::white); b->setColour (juce::TextButton::textColourOnId, juce::Colours::white); content.addAndMakeVisible (*b); }
    wetBtn.setClickingTogglesState (true); wetBtn.setColour (juce::TextButton::textColourOffId, juce::Colours::white); wetBtn.setColour (juce::TextButton::textColourOnId, juce::Colours::white);
    wetBtn.setTooltip ("Output only the reverb (no dry signal); the MIX knob is bypassed"); content.addAndMakeVisible (wetBtn);
    wetA = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (proc.apvts, "wetOnly", wetBtn);
    startBtn.setTooltip ("Open the plugin with this preset by default");
    presetBox.setColour (juce::ComboBox::backgroundColourId, juce::Colour (0xcc101016)); presetBox.setColour (juce::ComboBox::textColourId, juce::Colours::white);
    presetBox.setColour (juce::ComboBox::outlineColourId, juce::Colour (0x77ffffff)); presetBox.setColour (juce::ComboBox::arrowColourId, kPink);
    presetBox.setTextWhenNothingSelected ("Preset"); content.addAndMakeVisible (presetBox);
    presetBox.onChange = [this]
    {
        const int i = presetBox.getSelectedId() - 1;
        if (i >= 0 && i < presetNames.size()) { proc.loadPreset (presetNames[i]); refreshAll(); }
    };
    auto step = [this] (int d)
    {
        const int n = presetBox.getNumItems(); if (n == 0) return;
        const int cur = presetBox.getSelectedItemIndex(); int idx = cur < 0 ? (d > 0 ? 0 : n - 1) : (cur + d + n) % n;
        presetBox.setSelectedItemIndex (idx, juce::sendNotification);
    };
    prevBtn.onClick = [step] { step (-1); }; nextBtn.onClick = [step] { step (1); };
    saveBtn.onClick = [this] { savePresetDialog(); };
    delBtn.onClick = [this] { const auto n = proc.currentPresetName(); if (proc.userPresetNames().contains (n)) { proc.deleteUserPreset (n); proc.apvts.state.setProperty ("preset", "", nullptr); refreshAll(); } };
    startBtn.onClick = [this]
    {
        const auto cur = proc.currentPresetName(); if (cur.isEmpty()) { savePresetDialog(); return; }
        proc.setStartupPreset (proc.startupPresetName() == cur ? juce::String() : cur); refreshAll();
    };
    proc.apvts.addParameterListener ("mode", &watch);
    refreshPresetList(); refreshAll();
    setResizeLimits (608, 336, 1520, 840); setResizable (true, true); if (auto* c = getConstrainer()) c->setFixedAspectRatio (760.0 / 420.0);
    setSize (760, 420);
}

TitReverbEditor::~TitReverbEditor() { proc.apvts.removeParameterListener ("mode", &watch); setLookAndFeel (nullptr); }

void TitReverbEditor::refreshPresetList()
{
    presetBox.clear (juce::dontSendNotification); presetNames.clear(); int id = 1;
    presetBox.addSectionHeading ("Factory");
    for (auto& n : proc.factoryPresetNames()) { presetNames.add (n); presetBox.addItem (n, id++); }
    const auto us = proc.userPresetNames();
    if (us.size() > 0) { presetBox.addSectionHeading ("User"); for (auto& n : us) { presetNames.add (n); presetBox.addItem (n, id++); } }
}

void TitReverbEditor::savePresetDialog()
{
    auto* w = new juce::AlertWindow ("Save preset", "Preset name:", juce::MessageBoxIconType::NoIcon);
    w->addTextEditor ("name", proc.currentPresetName().replace (" (default)", ""));
    w->addButton ("Save", 1, juce::KeyPress (juce::KeyPress::returnKey)); w->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));
    w->enterModalState (true, juce::ModalCallbackFunction::create ([this, w, safe = juce::Component::SafePointer<TitReverbEditor> (this)] (int r)
    {
        if (r == 1 && safe != nullptr) { proc.savePreset (w->getTextEditorContents ("name")); refreshPresetList(); refreshAll(); }
    }), true);
}

void TitReverbEditor::refreshAll()
{
    const int mode = (int) proc.apvts.getRawParameterValue ("mode")->load();
    for (int m = 0; m < kNumModes; ++m) modeBtn[m].setToggleState (m == mode, juce::dontSendNotification);
    const auto& vis = controlsForMode (mode);
    for (auto& k : knobs)
    {
        bool v = false; for (auto& pl : vis) if (k->id == pl.id) { v = true; k->l.setText (pl.label, juce::dontSendNotification); }
        k->s.setVisible (v); k->l.setVisible (v);
    }
    layoutKnobs();
    const auto cur = proc.currentPresetName(); const int i = presetNames.indexOf (cur);
    presetBox.setSelectedItemIndex (-1, juce::dontSendNotification);
    if (i >= 0) { int id = i + 1; presetBox.setSelectedId (id, juce::dontSendNotification); }
    startBtn.setToggleState (cur.isNotEmpty() && proc.startupPresetName() == cur, juce::dontSendNotification);
    delBtn.setEnabled (proc.userPresetNames().contains (cur));
    content.repaint();
}

void TitReverbEditor::layoutKnobs()
{
    const int mode = (int) proc.apvts.getRawParameterValue ("mode")->load();
    const auto& vis = controlsForMode (mode); const int n = (int) vis.size();
    const int perRow = n <= 5 ? n : (n + 1) / 2, rows = n <= 5 ? 1 : 2;
    auto a = knobArea.reduced (10, 8); a.removeFromBottom (24); const int cw = a.getWidth() / std::max (1, perRow), rh = a.getHeight() / rows;
    for (int i = 0; i < n; ++i)
    {
        for (auto& k : knobs) if (k->id == vis[(size_t) i].id)
        {
            juce::Rectangle<int> b ((i % perRow) * cw + a.getX(), (i / perRow) * rh + a.getY(), cw, rh);
            b = b.withSizeKeepingCentre (std::min (cw, 124), std::min (rh, 150));
            k->l.setBounds (b.removeFromTop (18)); k->s.setBounds (b);
        }
    }
}

void TitReverbEditor::resized()
{
    const double sc = juce::jmin (getWidth() / 760.0, getHeight() / 420.0);
    content.setBounds (0, 0, 760, 420); content.setTransform (juce::AffineTransform::scale ((float) sc));
    auto r = juce::Rectangle<int> (0, 0, 760, 420).reduced (14);
    auto top = r.removeFromTop (34); top.removeFromLeft (220);
    startBtn.setBounds (top.removeFromRight (70)); top.removeFromRight (6); delBtn.setBounds (top.removeFromRight (50)); top.removeFromRight (6); saveBtn.setBounds (top.removeFromRight (60)); top.removeFromRight (10);
    nextBtn.setBounds (top.removeFromRight (34)); top.removeFromRight (4); presetBox.setBounds (top.removeFromRight (230)); top.removeFromRight (4); prevBtn.setBounds (top.removeFromRight (34));
    r.removeFromTop (8);
    auto mb = r.removeFromTop (34); const int w = (mb.getWidth() - 6 * 8) / kNumModes;
    // orden en pantalla: Hall y 80s intercambiados (los indices internos no cambian, asi no se rompen presets ni proyectos)
    static const int order[kNumModes] = { Hall, Air, Plate, Chamber, M80s, Room, Shim };
    for (int k = 0; k < kNumModes; ++k) { modeBtn[order[k]].setBounds (mb.removeFromLeft (w)); mb.removeFromLeft (8); }
    r.removeFromTop (10); knobArea = r; wetBtn.setBounds (r.getRight() - 112, r.getBottom() - 34, 104, 26); knobArea.removeFromBottom (0); layoutKnobs();
}

void TitReverbEditor::paint (juce::Graphics& g)
{
    g.fillAll (juce::Colours::black);
    if (bg.isValid())
    {   // la imagen cubre toda la ventana sin deformarse (se recorta lo que sobra, centrado); se escala una sola vez por tamano
        const int W = getWidth(), H = getHeight();
        if (bgScaled.getWidth() != W || bgScaled.getHeight() != H)
        {
            const int iw = bg.getWidth(), ih = bg.getHeight();
            const double sc = juce::jmax ((double) W / iw, (double) H / ih); const int sw = juce::jmin (iw, (int) std::ceil (W / sc)), sh = juce::jmin (ih, (int) std::ceil (H / sc));
            bgScaled = juce::Image (juce::Image::RGB, W, H, false);
            juce::Graphics gg (bgScaled); gg.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
            gg.drawImage (bg, 0, 0, W, H, (iw - sw) / 2, (ih - sh) / 2, sw, sh);
        }
        g.drawImageAt (bgScaled, 0, 0);
    }
}
