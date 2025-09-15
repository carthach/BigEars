#include "PluginProcessor.h"
#include "PluginEditor.h"
#include <juce_gui_basics/juce_gui_basics.h>

//---------------------------------------------
// EQ EDITOR
//---------------------------------------------
GraphicEqPluginEditor::GraphicEqPluginEditor(PluginProcessor& p)
: AudioProcessorEditor(&p), processorRef(p)
{
    
    setLookAndFeel (&LookAndFeel_Dark::getDefaultLookAndFeel());

    addAndMakeVisible(spectrum);

    for (int i = 0; i < NUMBANDS; ++i)
    {
        auto* slider = &processorRef.sliders[i];
        addAndMakeVisible(slider);

        auto* label = new juce::Label();
        auto freq = eqFrequencies[i];
        // Format: remove decimals for round thousands (1k, 2k, 4k, 8k, 10k, 16k, 20k), keep one or two for others (1.25k, 6.3k)
        const bool isThousand = freq >= 1000.0f;
        juce::String text;
        if (isThousand)
        {
            const float kVal = freq / 1000.0f;
            const bool roundK = juce::approximatelyEqual(kVal, 1.0f) || juce::approximatelyEqual(kVal, 2.0f) || juce::approximatelyEqual(kVal, 4.0f) || juce::approximatelyEqual(kVal, 8.0f) || juce::approximatelyEqual(kVal, 10.0f) || juce::approximatelyEqual(kVal, 16.0f) || juce::approximatelyEqual(kVal, 20.0f);
            text = juce::String(kVal, roundK ? 0 : (juce::approximatelyEqual(kVal, 6.3f) ? 1 : 2)) + "k";
        }
        else
        {
            text = juce::String((int)freq);
        }
        label->setText(text, juce::dontSendNotification);
        label->setJustificationType(juce::Justification::centred);
        label->setColour(juce::Label::textColourId, juce::Colours::lightgrey);
        label->setFont(juce::FontOptions(11.0f));
        label->setMinimumHorizontalScale(0.4f);
        addAndMakeVisible(label);
        sliderLabels.add(label);
    }
    
    for(auto label : {"Input", "Pink", "White", "File"})
    {
        auto button = new juce::ToggleButton(label);
        button->setRadioGroupId(1);
        addAndMakeVisible(button);
        button->addListener(&processorRef);
        sourceButtons.add(button);
    }
    
    startTestButton.setButtonText("Start");
    startTestButton.addListener(&processorRef);
    addAndMakeVisible(startTestButton);
    
    loadFileButton.setButtonText("Load File");
    loadFileButton.addListener(this);
    addAndMakeVisible(loadFileButton);
    
    clearFileButton.setButtonText("Clear File");
    clearFileButton.addListener(this);
    addAndMakeVisible(clearFileButton);
    
    resetButton.setButtonText("Reset");
    resetButton.addListener(this);
    addAndMakeVisible(resetButton);
    
    loopButton.setButtonText("Loop");
    loopButton.setToggleState(true, juce::dontSendNotification);
    loopButton.addListener(this);
    addAndMakeVisible(loopButton);
    
    fileInfoLabel.setText("No file loaded", juce::dontSendNotification);
    fileInfoLabel.setColour(juce::Label::textColourId, juce::Colours::lightgrey);
    fileInfoLabel.setFont(juce::FontOptions(12.0f));
    addAndMakeVisible(fileInfoLabel);
    
    progressSlider.setSliderStyle(juce::Slider::LinearHorizontal);
    progressSlider.setRange(0.0, 1.0, 0.01);
    progressSlider.setValue(0.0);
    progressSlider.setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
    progressSlider.setEnabled(false);
    addAndMakeVisible(progressSlider);
    
    // Listen for changes from the processor
    processorRef.addChangeListener(this);
    
    // Start timer for progress updates
    startTimer(50); // Update every 50ms
    
    setSize (1000, 750);
}

GraphicEqPluginEditor::~GraphicEqPluginEditor() {
    setLookAndFeel (nullptr);
    for(auto b : sourceButtons)
        b->removeListener(&processorRef);
    processorRef.removeChangeListener(this);
}

void GraphicEqPluginEditor::paint(juce::Graphics& g)
{
    auto bounds = getLocalBounds().toFloat();
    
    // Skeuomorphic vintage EQ background with 3D effect
    juce::ColourGradient bgGradient(
        juce::Colour(0xff2A2A2A), bounds.getX(), bounds.getY(),
        juce::Colour(0xff1A1A1A), bounds.getX(), bounds.getBottom(),
        false
    );
    g.setGradientFill(bgGradient);
    g.fillRect(bounds);
    
    // Outer bevel highlight
    g.setColour(juce::Colour(0xff555555).withAlpha(0.3f));
    g.drawRect(bounds, 2.0f);
    
    // Inner shadow
    g.setColour(juce::Colour(0xff000000).withAlpha(0.2f));
    g.drawRect(bounds.reduced(1), 1.0f);

    auto titleBounds = bounds.removeFromTop(70);
    
    // Title with vintage styling and 3D effect
    g.setColour(juce::Colour(0xff000000).withAlpha(0.5f));
    juce::Font titleFont(28.0f, juce::Font::bold);
    g.setFont(titleFont);
    g.drawText("BigEars", titleBounds.translated(2, 2), juce::Justification::centred, true);
    
    g.setColour(juce::Colour(0xffFFD700).withAlpha(0.9f));
    g.drawText("BigEars", titleBounds, juce::Justification::centred, true);
    
    // Subtitle with 3D effect
    auto subtitleBounds = bounds.removeFromTop(20);
    g.setColour(juce::Colour(0xff000000).withAlpha(0.3f));
    g.setFont(12.0f);
    g.drawText("Frequency Training", subtitleBounds.translated(1, 1), juce::Justification::centred, true);
    
    g.setColour(juce::Colour(0xffCCCCCC).withAlpha(0.7f));
    g.drawText("Frequency Training", subtitleBounds, juce::Justification::centred, true);
    
    // Draw dB labels on the left that align with slider positions
    if (!spectrumAreaRect.isEmpty())
    {
        auto eqArea = spectrumAreaRect.toFloat();
        auto sliderArea = eqArea.withBottom(eqArea.getBottom() - 20); // Account for frequency labels
        
        g.setColour(juce::Colour(0xffCCCCCC));
        g.setFont(10.0f);
        const float dBMarks[] = { 15.0f, 12.0f, 6.0f, 0.0f, -6.0f, -12.0f, -15.0f };
        
        for (float dB : dBMarks)
        {
            float norm = (dB + 15.0f) / 30.0f; // Convert to 0-1 range (-15 to +15)
            float y = sliderArea.getBottom() - norm * sliderArea.getHeight();
            
            // Draw dB labels on the left
            juce::String label = juce::String((int)dB);
            if (dB > 0) label = "+" + label;
            g.drawText(label, juce::Rectangle<float>(sliderArea.getX() - 35, y - 6, 30, 12), 
                      juce::Justification::centredRight);
        }
    }
}

void GraphicEqPluginEditor::resized()
{
    auto content = getLocalBounds().reduced (20);
    content.setHeight(content.getHeight()/2);
    content.removeFromTop (70); // More space for title

    // Add left margin for dB labels like hardware
    const int leftMargin = 40;
    auto eqArea = content;
    eqArea.removeFromLeft(leftMargin);

    // Put spectrum behind the sliders, covering their area
    spectrum.setBounds(eqArea);
    spectrum.toBack();
    spectrumAreaRect = eqArea;

    // Center sliders with proper spacing like hardware
    int sliderWidth = juce::jmax(8, eqArea.getWidth() / NUMBANDS);
    int totalSliderWidth = sliderWidth * NUMBANDS;
    int startX = eqArea.getX() + (eqArea.getWidth() - totalSliderWidth) / 2;
    
    for (int i = 0; i < NUMBANDS; ++i)
    {
        auto sliderArea = juce::Rectangle<int>(startX + i * sliderWidth, eqArea.getY(), sliderWidth, eqArea.getHeight() - 20);
        processorRef.sliders[i].setBounds(sliderArea);
        sliderLabels[static_cast<int>(i)]->setBounds(sliderArea.withY(sliderArea.getBottom()).withHeight(16));
    }
    
    // Control panel layout
    auto controlY = content.getBottom() + 20;
    auto controlX = 20;
    
    // Source buttons in a row
    for(int i = 0; i < sourceButtons.size(); ++i)
    {
        sourceButtons[i]->setBounds(controlX + i * 120, controlY, 100, 25);
    }
    
    startTestButton.setBounds(controlX + sourceButtons.size() * 120, controlY, 100, 25);
    
    // File controls
    controlY += 40;
    loadFileButton.setBounds(controlX, controlY, 100, 25);
    clearFileButton.setBounds(controlX + 110, controlY, 100, 25);
    resetButton.setBounds(controlX + 220, controlY, 80, 25);
    loopButton.setBounds(controlX + 310, controlY, 80, 25);
    
    // File info and progress
    controlY += 35;
    fileInfoLabel.setBounds(controlX, controlY, 400, 20);
    progressSlider.setBounds(controlX, controlY + 25, 400, 20);
}

void GraphicEqPluginEditor::changeListenerCallback(juce::ChangeBroadcaster* source)
{
    if (source == &processorRef)
    {
        // Update file info when processor notifies of changes
        if (processorRef.hasAudioFile())
        {
            juce::String info = processorRef.getLoadedFileName();
            if (processorRef.getFileDuration() > 0.0)
            {
                info += " (" + juce::String(processorRef.getFileDuration(), 1) + "s)";
            }
            fileInfoLabel.setText(info, juce::dontSendNotification);
            fileInfoLabel.setColour(juce::Label::textColourId, juce::Colours::lightgreen);
            progressSlider.setEnabled(true);
        }
        else
        {
            fileInfoLabel.setText("No file loaded", juce::dontSendNotification);
            fileInfoLabel.setColour(juce::Label::textColourId, juce::Colours::lightgrey);
            progressSlider.setEnabled(false);
            progressSlider.setValue(0.0);
        }
    }
}

void GraphicEqPluginEditor::buttonClicked(juce::Button* button)
{
    if (button == &loadFileButton)
    {
        chooser = std::make_unique<juce::FileChooser>("Select an audio file...",
                                  juce::File(),
                                  "*.wav;*.aif;*.aiff;*.mp3;*.flac;*.ogg");
        
        chooser->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                           [this](const juce::FileChooser& fc)
                           {
                               if (fc.getResults().size() > 0)
                                   processorRef.loadAudioFile(fc.getResult());
                           });
    }
    else if (button == &clearFileButton)
    {
        processorRef.clearAudioFile();
    }
    else if (button == &resetButton)
    {
        processorRef.resetPlaybackPosition();
    }
    else if (button == &loopButton)
    {
        processorRef.setLooping(loopButton.getToggleState());
    }
}

void GraphicEqPluginEditor::timerCallback()
{
    // Update progress slider if file is loaded
    if (processorRef.hasAudioFile())
    {
        progressSlider.setValue(processorRef.getPlaybackProgress());
    }
}
