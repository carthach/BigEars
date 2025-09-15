#include "PluginProcessor.h"
#include "PluginEditor.h"

//==============================================================================
PluginProcessor::PluginProcessor()
     : AudioProcessor (BusesProperties()
                     #if ! JucePlugin_IsMidiEffect
                      #if ! JucePlugin_IsSynth
                       .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                      #endif
                       .withOutput ("Output", juce::AudioChannelSet::stereo(), true)
                     #endif
                       )
{
	for (int i = 0; i < NUMBANDS; ++i)
	{
		sliders[i].setBandIndex(i);
		sliders[i].addListener(this);
	}
    
    pinkNoise = std::make_unique<PinkNoise>(0.5, 0.0f);
    whiteNoise = std::make_unique<WhiteNoise>(0.25f);
}

PluginProcessor::~PluginProcessor()
{
}

//==============================================================================
const juce::String PluginProcessor::getName() const
{
    return JucePlugin_Name;
}

bool PluginProcessor::acceptsMidi() const
{
   #if JucePlugin_WantsMidiInput
    return true;
   #else
    return false;
   #endif
}

bool PluginProcessor::producesMidi() const
{
   #if JucePlugin_ProducesMidiOutput
    return true;
   #else
    return false;
   #endif
}

bool PluginProcessor::isMidiEffect() const
{
   #if JucePlugin_IsMidiEffect
    return true;
   #else
    return false;
   #endif
}

double PluginProcessor::getTailLengthSeconds() const
{
    return 0.0;
}

int PluginProcessor::getNumPrograms()
{
    return 1;   // NB: some hosts don't cope very well if you tell them there are 0 programs,
                // so this should be at least 1, even if you're not really implementing programs.
}

int PluginProcessor::getCurrentProgram()
{
    return 0;
}

void PluginProcessor::setCurrentProgram (int index)
{
    juce::ignoreUnused (index);
}

const juce::String PluginProcessor::getProgramName (int index)
{
    juce::ignoreUnused (index);
    return {};
}

void PluginProcessor::changeProgramName (int index, const juce::String& newName)
{
    juce::ignoreUnused (index, newName);
}

//==============================================================================
void PluginProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    // Use this method as the place to do any pre-playback
    // initialisation that you need..
            
    juce::dsp::ProcessSpec spec;
    spec.sampleRate = sampleRate;
    spec.maximumBlockSize = samplesPerBlock;
    spec.numChannels = getTotalNumInputChannels();
    
    for(int i=0; i<NUMBANDS;++i)
    {
        auto & filter = filters[i];
        
        filter.prepare(spec);
        *filter.state = *juce::dsp::IIR::Coefficients<float>::makePeakFilter(sampleRate, 440.0f, qFactor, 1.0f);
        filter.reset();
    }
}

void PluginProcessor::releaseResources()
{
    // When playback stops, you can use this as an opportunity to free up any
    // spare memory, etc.
}

bool PluginProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
  #if JucePlugin_IsMidiEffect
    juce::ignoreUnused (layouts);
    return true;
  #else
    // This is the place where you check if the layout is supported.
    // In this template code we only support mono or stereo.
    if (layouts.getMainOutputChannelSet() != juce::AudioChannelSet::mono()
     && layouts.getMainOutputChannelSet() != juce::AudioChannelSet::stereo())
        return false;

    // This checks if the input layout matches the output layout
   #if ! JucePlugin_IsSynth
    if (layouts.getMainOutputChannelSet() != layouts.getMainInputChannelSet())
        return false;
   #endif

    return true;
  #endif
}

void PluginProcessor::processBlock (juce::AudioBuffer<float>& buffer,
                                              juce::MidiBuffer& midiMessages)
{
    juce::ignoreUnused (midiMessages);

    juce::ScopedNoDenormals noDenormals;
    auto totalNumInputChannels  = getTotalNumInputChannels();
    auto totalNumOutputChannels = getTotalNumOutputChannels();

    // In case we have more outputs than inputs, this code clears any output
    // channels that didn't contain input data, (because these aren't
    // guaranteed to be empty - they may contain garbage).
    // This is here to avoid people getting screaming feedback
    // when they first compile a plugin, but obviously you don't need to keep
    // this code if your algorithm always overwrites all the output channels.
    for (auto i = totalNumInputChannels; i < totalNumOutputChannels; ++i)
        buffer.clear (i, 0, buffer.getNumSamples());
    
    if(input == "Pink")
        pinkNoise->fillBuffer(buffer);
    if(input == "White")
        whiteNoise->fillBuffer(buffer);
    if(input == "File" && hasAudioFile())
    {
        // Play audio file using buffer.copyFrom
        auto numSamples = buffer.getNumSamples();
        auto fileSamples = audioFileBuffer.getNumSamples();
        auto remainingSamples = fileSamples - audioFilePosition;
        auto samplesToCopy = juce::jmin(numSamples, remainingSamples);
        
        if (samplesToCopy > 0)
        {
            // Copy available samples from the file
            for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
            {
                auto fileChannel = channel % audioFileBuffer.getNumChannels();
                buffer.copyFrom(channel, 0, audioFileBuffer, fileChannel, audioFilePosition, samplesToCopy);
            }
            audioFilePosition += samplesToCopy;
        }
        
        // Handle remaining samples in the buffer
        if (samplesToCopy < numSamples)
        {
            if (isLooping)
            {
                // Reset position and copy remaining samples from the beginning
                audioFilePosition = 0;
                auto remainingBufferSamples = numSamples - samplesToCopy;
                auto samplesFromStart = juce::jmin(remainingBufferSamples, fileSamples);
                
                for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
                {
                    auto fileChannel = channel % audioFileBuffer.getNumChannels();
                    buffer.copyFrom(channel, samplesToCopy, audioFileBuffer, fileChannel, 0, samplesFromStart);
                }
                audioFilePosition = samplesFromStart;
            }
            else
            {
                // Clear remaining samples
                for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
                {
                    buffer.clear(channel, samplesToCopy, numSamples - samplesToCopy);
                }
            }
        }
    }
    
    juce::dsp::AudioBlock<float> block(buffer);
    juce::dsp::ProcessContextReplacing<float> context(block);
    
    // Process filters
    for(auto & filter : filters)
        filter.process(context);
    
    // Accumulate mono into FIFO for spectrum analysis (post-filter)
    if (! fifoReady.load())
    {
        auto* left  = buffer.getReadPointer(0);
        auto* right = buffer.getNumChannels() > 1 ? buffer.getReadPointer(1) : nullptr;
        const int num = buffer.getNumSamples();

        for (int i = 0; i < num; ++i)
        {
            const float mono = right ? 0.5f * (left[i] + right[i]) : left[i];
            fifoBuffer[(fifoWriteIndex++) % fftSize] = mono;
            if (fifoWriteIndex >= fftSize)
            {
                fifoWriteIndex = 0;
                fifoReady.store(true);
                break; // leave remaining samples for next block
            }
        }
    }
}

//==============================================================================
bool PluginProcessor::hasEditor() const
{
    return true; // (change this to false if you choose to not supply an editor)
}

juce::AudioProcessorEditor* PluginProcessor::createEditor()
{
    return new GraphicEqPluginEditor (*this);
}

//==============================================================================
void PluginProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    // You should use this method to store your parameters in the memory block.
    // You could do that either as raw data, or use the XML or ValueTree classes
    // as intermediaries to make it easy to save and load complex data.
    juce::ignoreUnused (destData);
}

void PluginProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    // You should use this method to restore your parameters from this memory block,
    // whose contents will have been created by the getStateInformation() call.
    juce::ignoreUnused (data, sizeInBytes);
}

//==============================================================================
// This creates new instances of the plugin..
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new PluginProcessor();
}

void PluginProcessor::runQuiz(bool quizStarted, float dB)
{
    if(quizStarted)
    {
        if(correctSlider)
            correctSlider->markSliderCorrect(false);
        juce::Random random;
        randomFilterID = random.nextInt(NUMBANDS);
        
        auto & filter = filters[randomFilterID];
        
        *filter.state = *juce::dsp::IIR::Coefficients<float>::makePeakFilter(getSampleRate(), eqFrequencies[randomFilterID], qFactor, juce::Decibels::decibelsToGain(dB));
    }
    else
        correctSlider->markSliderCorrect(true);
    
    quizIsRunning = quizStarted;
}

void PluginProcessor::sliderValueChanged(juce::Slider* slider)
{
    for (auto i=0; i<sliders.size(); ++i)
        if(slider == &sliders[i])
        {
            auto db = sliders[i].getValue();
            auto gain = juce::Decibels::decibelsToGain(db);
            auto & filter = filters[i];
            
            if(quizIsRunning && i == randomFilterID)
            {
                correctSlider = dynamic_cast<RackEqSlider *>(slider);
                runQuiz(false);
            }
            
            *filter.state = *juce::dsp::IIR::Coefficients<float>::makePeakFilter(getSampleRate(), eqFrequencies[i], qFactor,gain);
        }
}

void PluginProcessor::buttonClicked (juce::Button* button)
{    
    auto buttonText = button->getButtonText();
    
    if(buttonText == "Start")
    {
        if(correctSlider)
            correctSlider->markSliderCorrect(false);
        runQuiz(true, 12.0f);
        return;
    }
    
    input = buttonText;
}

void PluginProcessor::randomGain(float dB)
{
    juce::ignoreUnused(dB);
}

void PluginProcessor::buttonStateChanged (juce::Button* button)
{
    juce::ignoreUnused(button);
}

bool PluginProcessor::pullNextFifoBlock(float* dest, int numSamples)
{
    if (! fifoReady.load() || numSamples > fftSize)
        return false;

    // Copy a contiguous window starting at 0 (the writer resets to 0 when ready)
    // This keeps things simple; a more robust ring-buffer strategy can be added later
    std::memcpy(dest, fifoBuffer.data(), static_cast<size_t>(numSamples) * sizeof(float));
    fifoReady.store(false);
    return true;
}

void PluginProcessor::loadAudioFile(const juce::File& file)
{
    if (!file.exists())
    {
        juce::AlertWindow::showMessageBoxAsync(juce::AlertWindow::WarningIcon,
            "File Not Found",
            "The selected file does not exist.");
        return;
    }
    
    juce::AudioFormatManager formatManager;
    formatManager.registerBasicFormats();
    
    std::unique_ptr<juce::AudioFormatReader> reader(formatManager.createReaderFor(file));
    
    if (reader != nullptr)
    {
        auto duration = (double)reader->lengthInSamples / reader->sampleRate;
        
        // Limit file length to 10 minutes to avoid memory issues
        if (duration > 600.0)
        {
            juce::AlertWindow::showMessageBoxAsync(juce::AlertWindow::WarningIcon,
                "File Too Long",
                "Audio file is too long. Please select a file shorter than 10 minutes.");
            return;
        }
        
        // Check if file has valid audio data
        if (reader->lengthInSamples <= 0 || reader->numChannels <= 0)
        {
            juce::AlertWindow::showMessageBoxAsync(juce::AlertWindow::WarningIcon,
                "Invalid Audio Data",
                "The selected file contains no valid audio data.");
            return;
        }
        
        // Load the audio file at its original sample rate
        audioFileBuffer.setSize((int)reader->numChannels, (int)reader->lengthInSamples);
        reader->read(&audioFileBuffer, 0, (int)reader->lengthInSamples, 0, true, true);
        
        audioFilePosition = 0;
        loadedFileName = file.getFileName();
        fileDuration = duration;
        
        // Notify the editor that a file was loaded
        sendChangeMessage();
    }
    else
    {
        juce::AlertWindow::showMessageBoxAsync(juce::AlertWindow::WarningIcon,
            "Invalid File",
            "Could not load the selected audio file. Please check the file format.\n\nSupported formats: WAV, AIFF, MP3, FLAC, OGG");
    }
}

void PluginProcessor::clearAudioFile()
{
    audioFileBuffer.setSize(0, 0);
    audioFilePosition = 0;
    loadedFileName = "";
    fileDuration = 0.0;
    sendChangeMessage();
}
