// Exercise the real ALSA player and Stream with ALSA's null PCM. Linker wrappers
// inject device failures without requiring a sound card or replacing Stream.
#include "client/player/alsa_player.hpp"
#include "client/time_provider.hpp"
#include <atomic>
#include <catch2/catch_test_macros.hpp>
#include <cerrno>
#include <chrono>
#include <cmath>
#include <cstring>
#include <functional>
#include <poll.h>
#include <sys/socket.h>
#include <thread>
#include <unistd.h>

using namespace std::chrono_literals;

namespace
{
std::atomic<int> opens{0}, closes{0}, writes{0}, audio_writes{0}, prepares{0};
std::atomic<int> wait_error{0}, write_error{0}, prepare_error{0};
std::atomic<bool> wait_timeout{false}, partial_write{false}, partial_ok{false};
bool force_unsigned = false;
size_t frame_size = 4;
unsigned char silence = 0;
std::atomic<int> params_error{0};
const char* pending_data = nullptr;
snd_pcm_uframes_t remaining = 0;
int partial_stage = 0;

// Mixer control with several poll descriptors
std::atomic<int> ctl_opens{0}, ctl_bad_closes{0}, ctl_dispatched{0};
std::atomic<int> ctl_read_fd{-1}, ctl_write_fd{-1};
std::atomic<long> mixer_volume{0};
std::atomic<int> mixer_switch{1};
int fake_handle = 0;
constexpr unsigned int CTL_DESCRIPTORS = 4;

bool eventually(const std::function<bool()>& condition, std::chrono::milliseconds timeout = 2s)
{
    const auto end = std::chrono::steady_clock::now() + timeout;
    while (!condition() && std::chrono::steady_clock::now() < end)
        std::this_thread::sleep_for(5ms);
    return condition();
}

struct Fixture
{
    boost::asio::io_context context;
    SampleFormat format;
    std::shared_ptr<Stream> stream;
    std::unique_ptr<player::AlsaPlayer> player;

    explicit Fixture(uint16_t bits = 16, uint32_t rate = 48000, uint16_t channels = 2,
                     ClientSettings::Mixer::Mode mixer = ClientSettings::Mixer::Mode::none)
        : format(rate, bits, channels), stream(std::make_shared<Stream>(format, format))
    {
        force_unsigned = bits == 8;
        frame_size = format.frameSize();
        silence = force_unsigned ? 0x80 : 0;
        params_error = 0;
        opens = closes = writes = audio_writes = prepares = 0;
        wait_error = write_error = prepare_error = 0;
        wait_timeout = partial_write = partial_ok = false;
        partial_stage = 0;
        ClientSettings::Player settings;
        settings.player_name = "alsa";
        settings.pcm_device.name = "null";
        settings.mixer.mode = mixer;
        stream->setBufferLen(100);
        player = std::make_unique<player::AlsaPlayer>(context, settings, stream);
        player->start();
    }

    ~Fixture()
    {
        player->stop();
    }

    void feed()
    {
        auto chunk = std::make_unique<msg::PcmChunk>(format, 200);
        std::memset(chunk->payload, 1, chunk->payloadSize);
        const auto timestamp = TimeProvider::sinceEpoche<chronos::usec>(TimeProvider::serverNow() - 50ms).count();
        chunk->timestamp = tv(timestamp / 1000000, timestamp % 1000000);
        stream->addChunk(std::move(chunk));
    }
};
} // namespace

extern "C"
{
    int __real_snd_pcm_open(snd_pcm_t**, const char*, snd_pcm_stream_t, int);
    int __wrap_snd_pcm_open(snd_pcm_t** pcm, const char* name, snd_pcm_stream_t stream, int mode)
    {
        // The production player must use nonblocking writes for stop() to stay bounded.
        if (!(mode & SND_PCM_NONBLOCK))
            return -EINVAL;
        ++opens;
        return __real_snd_pcm_open(pcm, name, stream, mode);
    }
    int __real_snd_pcm_close(snd_pcm_t*);
    int __wrap_snd_pcm_close(snd_pcm_t* pcm)
    {
        ++closes;
        return __real_snd_pcm_close(pcm);
    }
    int __real_snd_pcm_hw_params_set_format(snd_pcm_t*, snd_pcm_hw_params_t*, snd_pcm_format_t);
    int __wrap_snd_pcm_hw_params_set_format(snd_pcm_t* pcm, snd_pcm_hw_params_t* params, snd_pcm_format_t format)
    {
        if (force_unsigned && format == SND_PCM_FORMAT_S8)
            return -EINVAL;
        return __real_snd_pcm_hw_params_set_format(pcm, params, format);
    }
    int __real_snd_pcm_hw_params(snd_pcm_t*, snd_pcm_hw_params_t*);
    int __wrap_snd_pcm_hw_params(snd_pcm_t* pcm, snd_pcm_hw_params_t* params)
    {
        const int error = params_error.exchange(0);
        return error ? error : __real_snd_pcm_hw_params(pcm, params);
    }
    int __real_snd_pcm_prepare(snd_pcm_t*);
    int __wrap_snd_pcm_prepare(snd_pcm_t* pcm)
    {
        ++prepares;
        const int error = prepare_error.exchange(0);
        return error ? error : __real_snd_pcm_prepare(pcm);
    }
    int __wrap_snd_pcm_wait(snd_pcm_t*, int timeout)
    {
        std::this_thread::sleep_for(wait_timeout ? std::chrono::milliseconds(timeout) : 2ms);
        const int error = wait_error.exchange(0);
        return error ? error : (wait_timeout ? 0 : 1);
    }
    snd_pcm_sframes_t __real_snd_pcm_writei(snd_pcm_t*, const void*, snd_pcm_uframes_t);
    snd_pcm_sframes_t __wrap_snd_pcm_writei(snd_pcm_t* pcm, const void* data, snd_pcm_uframes_t frames)
    {
        const int error = write_error.load();
        if (error)
        {
            if (error != -EAGAIN)
                write_error = 0;
            return error;
        }
        if (partial_write && partial_stage == 0 && frames > 1)
        {
            const auto count = frames / 2;
            pending_data = static_cast<const char*>(data) + count * frame_size;
            remaining = frames - count;
            partial_stage = 1;
            return __real_snd_pcm_writei(pcm, data, count);
        }
        if (partial_write && partial_stage == 1)
        {
            partial_stage = 2;
            return -EAGAIN;
        }
        if (partial_write && partial_stage == 2)
        {
            partial_ok = (data == pending_data && frames == remaining);
            partial_write = false;
        }
        ++writes;
        const auto* bytes = static_cast<const unsigned char*>(data);
        for (size_t i = 0; i < frames * frame_size; ++i)
        {
            if (bytes[i] != silence)
            {
                ++audio_writes;
                break;
            }
        }
        return __real_snd_pcm_writei(pcm, data, frames);
    }

    int __wrap_snd_ctl_open(snd_ctl_t** ctl, const char*, int mode)
    {
        // Events are read until there are no more, this must not block
        if (!(mode & SND_CTL_NONBLOCK))
            return -EINVAL;
        int fds[2];
        if (socketpair(AF_UNIX, SOCK_STREAM, 0, fds) != 0)
            return -errno;
        ctl_read_fd = fds[0];
        ctl_write_fd = fds[1];
        *ctl = reinterpret_cast<snd_ctl_t*>(&fake_handle);
        ++ctl_opens;
        return 0;
    }
    int __wrap_snd_ctl_close(snd_ctl_t*)
    {
        // Fails if the player has closed a descriptor that belongs to ALSA
        if (close(ctl_read_fd.exchange(-1)) != 0)
            ++ctl_bad_closes;
        if (close(ctl_write_fd.exchange(-1)) != 0)
            ++ctl_bad_closes;
        return 0;
    }
    int __wrap_snd_ctl_subscribe_events(snd_ctl_t*, int)
    {
        return 0;
    }
    int __wrap_snd_ctl_poll_descriptors_count(snd_ctl_t*)
    {
        return CTL_DESCRIPTORS;
    }
    int __wrap_snd_ctl_poll_descriptors(snd_ctl_t*, struct pollfd* fds, unsigned int space)
    {
        if (space < CTL_DESCRIPTORS)
            return -EINVAL;
        const int fd = ctl_read_fd;
        fds[0] = {fd, 0, 0};       // only errors
        fds[1] = {-1, POLLOUT, 0}; // not in use
        fds[2] = {fd, POLLIN, 0};
        fds[3] = {fd, POLLIN, 0}; // listed twice
        return CTL_DESCRIPTORS;
    }
    int __wrap_snd_ctl_poll_descriptors_revents(snd_ctl_t*, struct pollfd* fds, unsigned int count, unsigned short* revents)
    {
        *revents = 0;
        for (unsigned int i = 0; i < count; ++i)
            *revents |= fds[i].revents;
        if (*revents & POLLIN)
            ++ctl_dispatched;
        return 0;
    }
    int __wrap_snd_ctl_read(snd_ctl_t*, snd_ctl_event_t*)
    {
        // The event is zero-initialized: SND_CTL_EVENT_ELEM
        char byte;
        return recv(ctl_read_fd, &byte, 1, MSG_DONTWAIT) == 1 ? 1 : -EAGAIN;
    }

    int __wrap_snd_mixer_open(snd_mixer_t** mixer, int)
    {
        *mixer = reinterpret_cast<snd_mixer_t*>(&fake_handle);
        return 0;
    }
    int __wrap_snd_mixer_close(snd_mixer_t*)
    {
        return 0;
    }
    int __wrap_snd_mixer_attach(snd_mixer_t*, const char*)
    {
        return 0;
    }
    int __wrap_snd_mixer_selem_register(snd_mixer_t*, struct snd_mixer_selem_regopt*, snd_mixer_class_t**)
    {
        return 0;
    }
    int __wrap_snd_mixer_load(snd_mixer_t*)
    {
        return 0;
    }
    snd_mixer_elem_t* __wrap_snd_mixer_find_selem(snd_mixer_t*, const snd_mixer_selem_id_t*)
    {
        return reinterpret_cast<snd_mixer_elem_t*>(&fake_handle);
    }
    int __wrap_snd_mixer_handle_events(snd_mixer_t*)
    {
        return 0;
    }
    int __wrap_snd_mixer_selem_set_playback_switch_all(snd_mixer_elem_t*, int value)
    {
        mixer_switch = value;
        return 0;
    }
    int __wrap_snd_mixer_selem_get_playback_switch(snd_mixer_elem_t*, snd_mixer_selem_channel_id_t, int* value)
    {
        *value = mixer_switch;
        return 0;
    }
    int __wrap_snd_mixer_selem_get_playback_dB_range(snd_mixer_elem_t*, long*, long*)
    {
        return -EINVAL;
    }
    int __wrap_snd_mixer_selem_get_playback_volume_range(snd_mixer_elem_t*, long* min, long* max)
    {
        *min = 0;
        *max = 100;
        return 0;
    }
    int __wrap_snd_mixer_selem_set_playback_volume_all(snd_mixer_elem_t*, long value)
    {
        mixer_volume = value;
        return 0;
    }
    int __wrap_snd_mixer_selem_get_playback_volume(snd_mixer_elem_t*, snd_mixer_selem_channel_id_t, long* value)
    {
        *value = mixer_volume;
        return 0;
    }
}

TEST_CASE("ALSA bridges a brief stream gap with silence and resumes audio", "[alsa]")
{
    Fixture f;
    REQUIRE(eventually([] { return writes > 3; }));
    REQUIRE(audio_writes == 0);
    f.feed();
    REQUIRE(eventually([] { return audio_writes > 0; }));
    const auto before = writes.load();
    std::this_thread::sleep_for(250ms);
    REQUIRE(writes > before);
    const auto audio_before = audio_writes.load();
    f.feed();
    REQUIRE(eventually([&] { return audio_writes > audio_before; }));
    REQUIRE(opens == 1);
    REQUIRE(closes == 0);
}

TEST_CASE("ALSA releases an idle device even when readiness keeps timing out", "[alsa]")
{
    Fixture f;
    wait_timeout = true;
    REQUIRE(eventually([] { return closes > 0; }, 6s));
    REQUIRE(opens == 1);
    wait_timeout = false;
    f.feed();
    REQUIRE(eventually([] { return opens > 1 && audio_writes > 0; }));
}

TEST_CASE("ALSA checks recovery and reopens a device that cannot be prepared", "[alsa]")
{
    Fixture f;
    REQUIRE(eventually([] { return writes > 0; }));
    SECTION("underrun during wait")
    {
        wait_error = -EPIPE;
    }
    SECTION("underrun during write")
    {
        write_error = -EPIPE;
    }
    SECTION("suspend during wait")
    {
        wait_error = -ESTRPIPE;
    }
    SECTION("suspend during write")
    {
        write_error = -ESTRPIPE;
    }
    REQUIRE(eventually([] { return prepares > 0; }));
    const auto previous_opens = opens.load();
    prepare_error = -EIO;
    wait_error = -EPIPE;
    REQUIRE(eventually([&] { return opens > previous_opens; }));
    f.feed();
    REQUIRE(eventually([] { return audio_writes > 0; }));
}

TEST_CASE("ALSA preserves the pending_data of partial nonblocking writes", "[alsa]")
{
    Fixture f;
    partial_write = true;
    REQUIRE(eventually([] { return partial_ok.load(); }));
}

TEST_CASE("ALSA reopens stalled writes and stops promptly", "[alsa]")
{
    Fixture f;
    REQUIRE(eventually([] { return writes > 0; }));
    write_error = -EAGAIN;
    REQUIRE(eventually([] { return opens > 1; }));
    const auto start = std::chrono::steady_clock::now();
    f.player->stop();
    REQUIRE(std::chrono::steady_clock::now() - start < 500ms);
}


TEST_CASE("ALSA uses the unsigned midpoint for 8-bit silence", "[alsa]")
{
    Fixture f(8);
    REQUIRE(eventually([] { return writes > 3; }));
    REQUIRE(audio_writes == 0);
    f.feed();
    REQUIRE(eventually([] { return audio_writes > 0; }));
}

TEST_CASE("ALSA closes a partially initialized device before retrying", "[alsa]")
{
    Fixture f;
    REQUIRE(eventually([] { return writes > 0; }));
    params_error = -EIO;
    write_error = -ENODEV;
    REQUIRE(eventually([] { return opens >= 3 && closes >= 2; }));
    f.feed();
    REQUIRE(eventually([] { return audio_writes > 0; }));
}

TEST_CASE("ALSA stops promptly while waiting for a stream after idle close", "[alsa]")
{
    Fixture f;
    REQUIRE(eventually([] { return closes > 0; }, 6s));
    const auto start = std::chrono::steady_clock::now();
    f.player->stop();
    REQUIRE(std::chrono::steady_clock::now() - start < 500ms);
}


TEST_CASE("ALSA can stop and restart with announcement sample formats", "[alsa]")
{
    {
        Fixture music(16, 48000, 2);
        music.feed();
        REQUIRE(eventually([] { return audio_writes > 0; }));
    }
    {
        Fixture announcement(16, 22050, 1);
        announcement.feed();
        REQUIRE(eventually([] { return audio_writes > 0; }));
    }
    {
        Fixture music(24, 44100, 2);
        music.feed();
        REQUIRE(eventually([] { return audio_writes > 0; }));
    }
}

TEST_CASE("ALSA reports volume changes of a mixer with several poll descriptors", "[alsa]")
{
    ctl_opens = ctl_bad_closes = ctl_dispatched = 0;
    {
        Fixture f(16, 48000, 2, ClientSettings::Mixer::Mode::hardware);
        REQUIRE(ctl_opens == 1);

        int changes = 0;
        player::Player::Volume reported;
        f.player->setVolumeCallback([&](const player::Player::Volume& volume)
        {
            reported = volume;
            ++changes;
        });
        // Change the volume on the device and wait for the notification
        auto change = [&](long volume)
        {
            const auto before = changes;
            mixer_volume = volume;
            REQUIRE(send(ctl_write_fd, "x", 1, MSG_NOSIGNAL) == 1);
            REQUIRE(eventually([&]
            {
                f.context.restart();
                f.context.run_for(10ms);
                return changes > before;
            }));
            REQUIRE(std::abs(reported.volume - static_cast<double>(volume) / 100.) < 0.001);
            REQUIRE(!reported.mute);
        };

        f.player->setVolume({0.5, false});
        REQUIRE(mixer_volume == 50);
        // Changes within one second after a change by the server are ignored
        std::this_thread::sleep_for(1100ms);
        change(30);
        change(70);
        REQUIRE(ctl_dispatched > 0);

        // The mixer is opened again together with the device
        write_error = -ENODEV;
        REQUIRE(eventually([] { return ctl_opens > 1; }));
        // The player sets its volume again, this also counts as a change by the server
        std::this_thread::sleep_for(1200ms);
        REQUIRE(mixer_volume == 70);
        change(20);
        change(40);
    }
    REQUIRE(ctl_bad_closes == 0);
}
