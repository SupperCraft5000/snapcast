/***
    This file is part of snapcast
    Copyright (C) 2014-2025  Johannes Pohl

    This program is free software: you can redistribute it and/or modify
    it under the terms of the GNU General Public License as published by
    the Free Software Foundation, either version 3 of the License, or
    (at your option) any later version.

    This program is distributed in the hope that it will be useful,
    but WITHOUT ANY WARRANTY; without even the implied warranty of
    MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
    GNU General Public License for more details.

    You should have received a copy of the GNU General Public License
    along with this program.  If not, see <http://www.gnu.org/licenses/>.
***/

#include "server/streamreader/meta_stream.hpp"
#include "server/streamreader/tcp_stream.hpp"

#include "common/snap_exception.hpp"

#include <algorithm>
#include <boost/asio/write.hpp>
#include <catch2/catch_test_macros.hpp>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <vector>
#if defined(__linux__) || defined(__APPLE__) || defined(__FreeBSD__)
#include <netinet/tcp.h>
#endif

using namespace std::chrono_literals;

namespace
{
struct Listener : streamreader::PcmStream::Listener
{
    std::vector<std::vector<char>> chunks;
    // start of the encoded chunks, as sent to the clients
    std::vector<std::chrono::microseconds> timestamps;
    size_t resyncs{0};
    void onPropertiesChanged(const streamreader::PcmStream*, const Properties&) override
    {
    }
    void onStateChanged(const streamreader::PcmStream*, streamreader::ReaderState) override
    {
    }
    void onChunkRead(const streamreader::PcmStream*, const msg::PcmChunk& chunk) override
    {
        chunks.emplace_back(chunk.payload, chunk.payload + chunk.payloadSize);
    }
    void onChunkEncoded(const streamreader::PcmStream*, std::shared_ptr<msg::PcmChunk> chunk, double) override
    {
        timestamps.push_back(std::chrono::seconds(chunk->timestamp.sec) + std::chrono::microseconds(chunk->timestamp.usec));
    }
    void onResync(const streamreader::PcmStream*, double) override
    {
        ++resyncs;
    }
    /// @return number of chunks of 20 ms that don't start at the end of the previous one
    size_t jumps() const
    {
        size_t result = 0;
        for (size_t n = 1; n < timestamps.size(); ++n)
        {
            if (std::abs((timestamps[n] - timestamps[n - 1] - 20ms).count()) > 1)
                ++result;
        }
        return result;
    }
};

struct TestStream : streamreader::TcpStream
{
    using TcpStream::TcpStream;
    tcp::socket& socket()
    {
        return *stream_;
    }
    // The encoder retains its owner through its callback; clear it in test cleanup.
    void releaseEncoder()
    {
        encoder_.reset();
    }
};

struct Fixture
{
    boost::asio::io_context io;
    Listener listener;
    std::shared_ptr<TestStream> source;
    unsigned short port;

    Fixture(const std::string& keepalive = "0", const std::string& format = "44100:16:2", const ServerSettings& settings = {})
    {
        tcp::acceptor reservation(io, tcp::endpoint(tcp::v4(), 0));
        port = reservation.local_endpoint().port();
        reservation.close();
        StreamUri uri("tcp://127.0.0.1:" + std::to_string(port) + "?name=test&codec=pcm&sampleformat=" + format + "&keepalive=" + keepalive);
        source = std::make_shared<TestStream>(&listener, io, settings, uri, streamreader::PcmStream::Source::config);
        source->start();
    }
    ~Fixture()
    {
        if (source)
        {
            source->stop();
            source->releaseEncoder();
        }
        pump(5ms);
    }
    void pump(std::chrono::milliseconds duration)
    {
        io.restart();
        io.run_for(duration);
    }
    tcp::socket connect()
    {
        tcp::socket socket(io);
        socket.connect(tcp::endpoint(boost::asio::ip::make_address("127.0.0.1"), port));
        pump(2ms);
        return socket;
    }
    void send(tcp::socket& socket, char value, size_t size = 3528)
    {
        std::vector<char> data(size, value);
        boost::asio::write(socket, boost::asio::buffer(data));
    }
};
} // namespace

TEST_CASE("TCP replacement cancels the old pacing timer", "[tcp]")
{
    Fixture f;
    auto old = f.connect();
    f.send(old, 1);
    f.pump(2ms); // The completed chunk schedules the next read in 20ms.
    REQUIRE(f.listener.chunks.size() == 1);
    auto current = f.connect();
    f.pump(40ms); // Let the old pacing timer expire while the new read is pending.
    f.send(current, 2, 3528 * 3);
    f.pump(5ms);
    REQUIRE(f.listener.chunks.size() == 2); // Only one chunk before the next pacing tick.
    f.pump(80ms);
    REQUIRE(f.listener.chunks.size() == 4);
    for (size_t i = 1; i < f.listener.chunks.size(); ++i)
        REQUIRE(std::all_of(f.listener.chunks[i].begin(), f.listener.chunks[i].end(), [](char value) { return value == 2; }));
}

TEST_CASE("TCP replacement discards a partial chunk and survives EOF", "[tcp]")
{
    Fixture f;
    auto old = f.connect();
    f.send(old, 1, 100);
    f.pump(2ms);
    auto current = f.connect();
    f.send(current, 2);
    f.pump(30ms);
    REQUIRE(f.listener.chunks.size() == 1);
    REQUIRE(std::all_of(f.listener.chunks.back().begin(), f.listener.chunks.back().end(), [](char value) { return value == 2; }));
    current.close();
    auto next = f.connect();
    f.send(next, 3, 3528 * 2);
    f.pump(150ms); // Includes the old read-error reconnect delay.
    REQUIRE(f.listener.chunks.size() == 3);
    REQUIRE(std::all_of(f.listener.chunks.back().begin(), f.listener.chunks.back().end(), [](char value) { return value == 3; }));
}

TEST_CASE("Silence switches the stream to idle after silence_threshold", "[tcp]")
{
    // Sends 20 ms of audio, followed by 60 ms of silence, and returns the state after the last chunk has been read
    auto state_after_silence = [](const std::string& params)
    {
        Fixture f("0", "44100:16:2" + params);
        auto sender = f.connect();
        f.send(sender, 1);
        f.send(sender, 0, 3528 * 3);
        for (int n = 0; (n < 200) && (f.listener.chunks.size() < 4); ++n)
            f.pump(2ms);
        REQUIRE(f.listener.chunks.size() == 4);
        return f.source->getState();
    };

    // The default is the idle_threshold
    REQUIRE(state_after_silence("&idle_threshold=1000") == streamreader::ReaderState::kPlaying);
    REQUIRE(state_after_silence("&idle_threshold=60") == streamreader::ReaderState::kIdle);
    // Both can be configured independently
    REQUIRE(state_after_silence("&idle_threshold=1000&silence_threshold=60") == streamreader::ReaderState::kIdle);
    REQUIRE(state_after_silence("&idle_threshold=60&silence_threshold=1000") == streamreader::ReaderState::kPlaying);
    // Silence is not detected
    REQUIRE(state_after_silence("&idle_threshold=60&silence_threshold=-1") == streamreader::ReaderState::kPlaying);
}

TEST_CASE("chunk_ms sets the duration of the chunks", "[tcp]")
{
    // 8 bit mono: one byte per frame
    auto check = [](const std::string& chunk_ms, size_t expected_ms, int buffer_ms = 1000)
    {
        ServerSettings settings;
        settings.stream.bufferMs = buffer_ms;
        Fixture f("0", "44100:8:1&chunk_ms=" + chunk_ms, settings);
        const size_t size = 44100 * expected_ms / 1000;
        auto sender = f.connect();
        f.send(sender, 1, size * 2);
        f.pump(5ms);
        // The second chunk is available, but must not be read faster than real time
        REQUIRE(f.listener.chunks.size() == 1);
        REQUIRE(f.listener.chunks.front().size() == size);
        for (size_t n = 0; (n < expected_ms + 200) && (f.listener.chunks.size() < 2); ++n)
            f.pump(1ms);
        REQUIRE(f.listener.timestamps.size() == 2);
        const auto duration = f.listener.timestamps[1] - f.listener.timestamps[0];
        REQUIRE(std::abs(duration.count() - static_cast<int64_t>(expected_ms) * 1000) <= 1);
    };

    check("20", 20);
    check("60", 60);
    // More than 4294 frames
    check("100", 100);
    check("200", 200);
    // Out of range
    check("1", 10);
    check("500", 200);
    // At most a quarter of the buffer
    check("500", 100, 400);
    check("20", 10, 20);
}

TEST_CASE("Duration of long chunks", "[tcp]")
{
    msg::PcmChunk chunk(SampleFormat(96000, 16, 2), 500);
    REQUIRE(chunk.duration<std::chrono::milliseconds>() == 500ms);
    REQUIRE(chunk.durationLeft<std::chrono::milliseconds>() == 500ms);
    chunk.seek(9600);
    REQUIRE(chunk.duration<std::chrono::milliseconds>() == 500ms);
    REQUIRE(chunk.durationLeft<std::chrono::milliseconds>() == 400ms);
}

TEST_CASE("Late audio moves the time line only if it cannot be caught up", "[tcp]")
{
    struct MetaFixture : Fixture
    {
        Listener meta_listener;
        std::shared_ptr<streamreader::MetaStream> meta;

        MetaFixture(const ServerSettings& settings) : Fixture("0", "44100:16:2&idle_threshold=1000", settings)
        {
            StreamUri uri("meta:///test?name=meta&codec=pcm&sampleformat=44100:16:2");
            meta = std::make_shared<streamreader::MetaStream>(&meta_listener, std::vector<std::shared_ptr<streamreader::PcmStream>>{source}, io, settings, uri,
                                                              streamreader::PcmStream::Source::config);
            meta->start();
        }
        ~MetaFixture()
        {
            // The source notifies the meta stream
            source->stop();
            pump(5ms);
        }
    };

    // Sends the first of 10 chunks, pauses the sender, and sends the remaining ones at once.
    // The second chunk is expected 40 ms after the first one at the latest.
    auto check = [](std::chrono::milliseconds pause, int buffer_ms, bool expect_jump)
    {
        ServerSettings settings;
        settings.stream.bufferMs = buffer_ms;
        MetaFixture f(settings);
        auto sender = f.connect();
        f.send(sender, 1);
        f.pump(pause);
        REQUIRE(f.listener.chunks.size() == 1);
        f.send(sender, 1, 3528 * 9);
        for (int n = 0; (n < 200) && (f.listener.chunks.size() < 10); ++n)
            f.pump(2ms);
        for (const auto* listener : {&f.listener, &f.meta_listener})
        {
            REQUIRE(listener->timestamps.size() == 10);
            REQUIRE((listener->jumps() > 0) == expect_jump);
            REQUIRE((listener->resyncs > 0) == expect_jump);
        }
    };

    // 20 ms late
    check(60ms, 1000, false);
    // 160 ms late
    check(200ms, 1000, true);
    // 20 ms are too much for a small buffer
    check(60ms, 100, true);
}

TEST_CASE("Stopping TCP cancels acceptance and pending handlers", "[tcp]")
{
    Fixture f;
    auto old = f.connect();
    f.source->stop();
    auto late = f.connect();
    f.send(late, 4);
    f.pump(40ms);
    REQUIRE(f.listener.chunks.empty());
    f.pump(150ms);
    // Only the fixture retains the source; no I/O handler and no encoder callback should.
    REQUIRE(f.source.use_count() == 1);
}

TEST_CASE("TCP converts packed 24 bit samples", "[tcp]")
{
    Fixture f("0", "44100:24:2&packed_s24le=true");
    auto sender = f.connect();
    // 20 ms: 882 frames, 2 channels, 3 bytes. The left samples are positive, the right ones negative.
    std::vector<char> data;
    for (size_t frame = 0; frame < 882 * 2; ++frame)
        for (unsigned char byte : {0x56, 0x34, 0x12, 0x01, 0x00, 0x80})
            data.push_back(static_cast<char>(byte));
    boost::asio::write(sender, boost::asio::buffer(data));
    f.pump(60ms);

    REQUIRE(f.listener.chunks.size() == 2);
    for (const auto& chunk : f.listener.chunks)
    {
        REQUIRE(chunk.size() == 882 * 2 * 4);
        std::vector<int32_t> samples(882 * 2);
        std::memcpy(samples.data(), chunk.data(), chunk.size());
        for (size_t n = 0; n < samples.size(); n += 2)
        {
            REQUIRE(samples[n] == 0x123456);
            REQUIRE(samples[n + 1] == -0x7FFFFF);
        }
    }
}

TEST_CASE("TCP reads 24 bit samples with 4 bytes by default", "[tcp]")
{
    Fixture f("0", "44100:24:2");
    auto sender = f.connect();
    f.send(sender, 1, 882 * 2 * 4);
    f.pump(5ms);
    REQUIRE(f.listener.chunks.size() == 1);
    REQUIRE(f.listener.chunks.front() == std::vector<char>(882 * 2 * 4, 1));
}

TEST_CASE("Packed 24 bit requires a matching sample format", "[tcp]")
{
    boost::asio::io_context io;
    Listener listener;
    StreamUri uri("tcp://127.0.0.1:0?name=test&codec=pcm&sampleformat=44100:16:2&packed_s24le=true");
    REQUIRE_THROWS_AS(TestStream(&listener, io, ServerSettings{}, uri, streamreader::PcmStream::Source::config), SnapException);
}

TEST_CASE("TCP keepalive is configurable in both modes", "[tcp]")
{
    auto check = [](tcp::socket& socket, int idle)
    {
        boost::asio::socket_base::keep_alive enabled;
        socket.get_option(enabled);
        REQUIRE(enabled.value() == (idle > 0));
#if defined(__linux__) || defined(__APPLE__) || defined(__FreeBSD__)
        if (idle > 0)
        {
            int value = 0;
            socklen_t size = sizeof(value);
#ifdef __APPLE__
            const int option = TCP_KEEPALIVE;
#else
            const int option = TCP_KEEPIDLE;
#endif
            REQUIRE(::getsockopt(socket.native_handle(), IPPROTO_TCP, option, &value, &size) == 0);
            REQUIRE(value == idle);
            REQUIRE(::getsockopt(socket.native_handle(), IPPROTO_TCP, TCP_KEEPINTVL, &value, &size) == 0);
            REQUIRE(value == 5);
            REQUIRE(::getsockopt(socket.native_handle(), IPPROTO_TCP, TCP_KEEPCNT, &value, &size) == 0);
            REQUIRE(value == 3);
        }
#endif
    };
    for (const auto& setting : {std::string("0"), std::string("7"), std::string("20")})
    {
        Fixture f(setting);
        auto sender = f.connect();
        check(f.source->socket(), std::stoi(setting));
        tcp::acceptor server(f.io, tcp::endpoint(tcp::v4(), 0));
        StreamUri uri("tcp://127.0.0.1:" + std::to_string(server.local_endpoint().port()) +
                      "?mode=client&name=client&codec=pcm&sampleformat=44100:16:2&keepalive=" + setting);
        auto client = std::make_shared<TestStream>(&f.listener, f.io, ServerSettings{}, uri, streamreader::PcmStream::Source::config);
        client->start();
        auto peer = server.accept();
        f.pump(5ms);
        check(client->socket(), std::stoi(setting));
        client->stop();
        client->releaseEncoder();
        f.pump(5ms);
    }
}
