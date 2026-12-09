#include "audio_processor.hpp"
#include "fvad.h"
#include <cmath>
#include <iostream>
#include <utility>

namespace {
    constexpr int kSampleRate = 16000;
    constexpr int kFrameMs = 20;
    constexpr size_t kFrameSamples = kSampleRate * kFrameMs / 1000; // 320
    constexpr int kStartFrames = 4;
    constexpr int kEndFrames   = 40;     // 600 ms of silence ends a sentence
    constexpr double kMinRms   = 1300.0;

    constexpr size_t kPrerollSamples = kSampleRate * 300 / 1000;          // 300 ms
    constexpr size_t kMinUtteranceSamples = kSampleRate * 400 / 1000;     // ignore < 500 ms
    constexpr size_t kMaxUtteranceSamples = kSampleRate * 25;             // force cut at 25 s
    constexpr size_t kTrailingKeepFrames = 5;                             // keep 100 ms of end silence
}

AudioProcessor::AudioProcessor()
{
    m_vad = fvad_new();
    fvad_set_sample_rate(m_vad, kSampleRate);
    fvad_set_mode(m_vad, 3);
}

AudioProcessor::~AudioProcessor() {
    if (m_vad) fvad_free(m_vad);
}

AudioProcessor::AudioProcessor(AudioProcessor&& other) noexcept
    : m_total_samples(other.m_total_samples),
      m_vad_leftover(std::move(other.m_vad_leftover)),
      m_preroll(std::move(other.m_preroll)),
      m_utterance(std::move(other.m_utterance)),
      m_speech_run(other.m_speech_run),
      m_silence_run(other.m_silence_run),
      m_vad(other.m_vad),
      m_is_speaking(other.m_is_speaking),
      m_on_utterance(std::move(other.m_on_utterance))
{
    other.m_vad = nullptr;
}

AudioProcessor& AudioProcessor::operator=(AudioProcessor&& other) noexcept {
    if (this != &other) {
        if (m_vad) fvad_free(m_vad);
        m_total_samples = other.m_total_samples;
        m_vad_leftover = std::move(other.m_vad_leftover);
        m_preroll = std::move(other.m_preroll);
        m_utterance = std::move(other.m_utterance);
        m_speech_run = other.m_speech_run;
        m_silence_run = other.m_silence_run;
        m_vad = other.m_vad;
        m_is_speaking = other.m_is_speaking;
        m_on_utterance = std::move(other.m_on_utterance);
        other.m_vad = nullptr;
    }
    return *this;
}

void AudioProcessor::process_pcm_frame(const int16_t* samples, size_t sample_count) {
    m_total_samples += sample_count;
    feed_vad(samples, sample_count);
}

void AudioProcessor::finish_utterance() {
    const size_t before = m_utterance.size();

    // cut most of the trailing silence, keep a little
    const size_t trim = (kEndFrames - kTrailingKeepFrames) * kFrameSamples;
    if (m_utterance.size() > trim) m_utterance.resize(m_utterance.size() - trim);

    std::cout << "[DEBUG] utterance " << before / 16 << " ms, "
              << m_utterance.size() / 16 << " ms after trim" << std::endl;

    if (m_utterance.size() >= kMinUtteranceSamples && m_on_utterance) {
        m_on_utterance(std::move(m_utterance));
    } else {
        std::cout << "[DEBUG] dropped: too short" << std::endl;
    }
    m_utterance.clear();
}

void AudioProcessor::feed_vad(const int16_t* samples, size_t sample_count) {
    if (!m_vad) return;

    m_vad_leftover.insert(m_vad_leftover.end(), samples, samples + sample_count);

    while (m_vad_leftover.size() >= kFrameSamples) {
        const int16_t* frame = m_vad_leftover.data();

        double sum = 0.0;
        for (size_t i = 0; i < kFrameSamples; ++i) {
            double s = frame[i];
            sum += s * s;
        }
        double rms = std::sqrt(sum / kFrameSamples);

        int result = fvad_process(m_vad, frame, kFrameSamples);
        bool speech_now = (result == 1) && (rms > kMinRms);

        if (speech_now) { m_speech_run++; m_silence_run = 0; }
        else            { m_silence_run++; m_speech_run = 0; }

        if (!m_is_speaking) {
            // keep the last ~300 ms so the first word is not clipped
            m_preroll.insert(m_preroll.end(), frame, frame + kFrameSamples);
            if (m_preroll.size() > kPrerollSamples) {
                m_preroll.erase(m_preroll.begin(),
                                m_preroll.begin() + (m_preroll.size() - kPrerollSamples));
            }
            if (m_speech_run >= kStartFrames) {
                m_is_speaking = true;
                m_utterance = std::move(m_preroll);
                m_preroll.clear();
                std::cout << "\n[VAD] Speech started" << std::endl;
            }
        } else {
            m_utterance.insert(m_utterance.end(), frame, frame + kFrameSamples);
            if (m_silence_run >= kEndFrames) {
                m_is_speaking = false;
                std::cout << "[VAD] Speech ended" << std::endl;
                finish_utterance();
            } else if (m_utterance.size() >= kMaxUtteranceSamples) {
                // very long sentence: send it and keep listening
                if (m_on_utterance) m_on_utterance(std::move(m_utterance));
                m_utterance.clear();
            }
        }

        m_vad_leftover.erase(m_vad_leftover.begin(),
                             m_vad_leftover.begin() + kFrameSamples);
    }
}

size_t AudioProcessor::get_total_samples_received() const {
    return m_total_samples;
}