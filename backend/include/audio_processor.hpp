#ifndef AUDIO_PROCESSOR_HPP
#define AUDIO_PROCESSOR_HPP

#include <vector>
#include <cstdint>
#include <cstddef>
#include <functional>
#include <utility>

struct Fvad;

class AudioProcessor {
public:
    using UtteranceCallback = std::function<void(std::vector<int16_t>)>;

    AudioProcessor();
    ~AudioProcessor();

    AudioProcessor(const AudioProcessor&) = delete;
    AudioProcessor& operator=(const AudioProcessor&) = delete;
    AudioProcessor(AudioProcessor&& other) noexcept;
    AudioProcessor& operator=(AudioProcessor&& other) noexcept;

    void process_pcm_frame(const int16_t* samples, size_t sample_count);
    size_t get_total_samples_received() const;

    // Called with the audio of one finished sentence (16 kHz mono int16)
    void set_utterance_callback(UtteranceCallback cb) { m_on_utterance = std::move(cb); }

private:
    void feed_vad(const int16_t* samples, size_t sample_count);
    void finish_utterance();

    size_t m_total_samples = 0;
    std::vector<int16_t> m_vad_leftover;
    std::vector<int16_t> m_preroll;    // last ~300 ms before speech starts
    std::vector<int16_t> m_utterance;  // audio of the current sentence
    int m_speech_run = 0;
    int m_silence_run = 0;

    Fvad* m_vad = nullptr;
    bool m_is_speaking = false;
    UtteranceCallback m_on_utterance;
};

#endif