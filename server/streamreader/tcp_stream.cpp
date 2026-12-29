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

// prototype/interface header file
#include "tcp_stream.hpp"

// local headers
#include "common/aixlog.hpp"
#include "common/snap_exception.hpp"
#include "common/str_compat.hpp"

// 3rd party headers
#include <boost/asio/connect.hpp>
#include <boost/asio/socket_base.hpp>

// standard headers
#include <chrono>
#include <cstdint>
#include <memory>
#if defined(__linux__) || defined(__APPLE__) || defined(__FreeBSD__)
#include <netinet/tcp.h>
#endif


using namespace std;

namespace streamreader
{

static constexpr auto LOG_TAG = "TcpStream";

TcpStream::TcpStream(PcmStream::Listener* pcmListener, boost::asio::io_context& ioc, const ServerSettings& server_settings, const StreamUri& uri,
                     PcmStream::Source source)
    : AsioStream<tcp::socket>(pcmListener, ioc, server_settings, uri, source), resolver_(strand_), reconnect_timer_(strand_)
{
    static constexpr uint16_t DEFAULT_PORT = 4953;
    host_ = uri_.host;
    port_ = uri_.port.value_or(DEFAULT_PORT);

    keepalive_idle_ = cpt::stoi(uri_.getQuery("keepalive", "20"));
    if (keepalive_idle_ < 0)
        throw SnapException("keepalive must be non-negative (seconds)");

    packed_s24le_ = (uri_.getQuery("packed_s24le", "false") == "true");
    if (packed_s24le_ && (sampleFormat_.bits() != 24))
        throw SnapException("packed_s24le requires a sampleformat with 24 bits, configured: " + sampleFormat_.toString());

    auto mode = uri_.getQuery("mode", "server");
    if (mode == "server")
        is_server_ = true;
    else if (mode == "client")
        is_server_ = false;
    else
        throw SnapException("mode must be 'client' or 'server'");

    port_ = cpt::stoi(uri_.getQuery("port", cpt::to_string(port_)), port_);

    LOG(INFO, LOG_TAG) << "TcpStream host: " << host_ << ", port: " << port_ << ", is server: " << is_server_ << "\n";
    if (is_server_)
        acceptor_ = make_unique<tcp::acceptor>(strand_, tcp::endpoint(boost::asio::ip::make_address(host_), port_));
}


void TcpStream::connect()
{
    if (!active_)
        return;

    if (is_server_)
    {
        if (!accepting_)
            start_accept();
    }
    else
    {
        stream_ = make_unique<tcp::socket>(strand_);
        auto stream = stream_;
        const auto generation = generation_;
        auto retry = [this, self = shared_from_this(), generation]
        {
            wait(reconnect_timer_, 1s, [this, self, generation]
            {
                if (active_ && (generation == generation_))
                    connect();
            });
        };

        auto on_connected = [this, self = shared_from_this(), stream, generation, retry](const boost::system::error_code& ec)
        {
            if (!active_ || (generation != generation_))
                return;

            if (!ec)
            {
                configure_socket(*stream);
                LOG(DEBUG, LOG_TAG) << "Connected\n";
                on_connect();
            }
            else
            {
                LOG(DEBUG, LOG_TAG) << "Connect failed: " << ec.message() << "\n";
                retry();
            }
        };

        // Nothing to resolve if the host is an IP address
        boost::system::error_code address_ec;
        const auto address = boost::asio::ip::make_address(host_, address_ec);
        if (!address_ec)
        {
            stream->async_connect(tcp::endpoint(address, port_), on_connected);
            return;
        }

        // Resolve on every attempt, the address of the host might have changed
        resolver_.async_resolve(host_, cpt::to_string(port_),
                                [this, self = shared_from_this(), stream, generation, retry, on_connected](const boost::system::error_code& ec,
                                                                                                           const tcp::resolver::results_type& endpoints)
        {
            if (!active_ || (generation != generation_))
                return;

            if (ec)
            {
                LOG(DEBUG, LOG_TAG) << "Failed to resolve host '" << host_ << "': " << ec.message() << "\n";
                retry();
                return;
            }

            boost::asio::async_connect(*stream, endpoints, [on_connected](const boost::system::error_code& connect_ec, const tcp::endpoint& /*endpoint*/)
            { on_connected(connect_ec); });
        });
    }
}


void TcpStream::disconnect()
{
    reconnect_timer_.cancel();
    resolver_.cancel();
    // Keep accepting new connections as long as the stream is active
    if (!active_ && acceptor_)
        acceptor_->cancel();
    AsioStream<tcp::socket>::disconnect();
}


size_t TcpStream::readSize() const
{
    if (packed_s24le_)
        return static_cast<size_t>(chunk_->payloadSize) / 4 * 3;
    return AsioStream<tcp::socket>::readSize();
}


void TcpStream::fillChunk(const std::vector<char>& buffer)
{
    if (!packed_s24le_)
    {
        AsioStream<tcp::socket>::fillChunk(buffer);
        return;
    }

    // Snapcast uses 4 bytes for a 24 bit sample, the highest one is the sign extension
    char* dst = chunk_->payload;
    for (size_t src = 0; src + 2 < buffer.size(); src += 3)
    {
        *dst++ = buffer[src];
        *dst++ = buffer[src + 1];
        *dst++ = buffer[src + 2];
        *dst++ = ((static_cast<unsigned char>(buffer[src + 2]) & 0x80) != 0) ? static_cast<char>(0xFF) : 0;
    }
}


void TcpStream::start_accept()
{
    if (!active_ || accepting_)
        return;
    accepting_ = true;
    acceptor_->async_accept([this, self = shared_from_this()](boost::system::error_code ec, tcp::socket socket)
    {
        accepting_ = false;
        if (!active_)
            return;
        if (!ec)
        {
            configure_socket(socket);

            // Doesn't throw if the client is already gone
            boost::system::error_code endpoint_ec;
            const auto endpoint = socket.remote_endpoint(endpoint_ec);
            LOG(NOTICE, LOG_TAG) << "New client connection: " << (endpoint_ec ? endpoint_ec.message() : endpoint.address().to_string()) << "\n";
            AsioStream<tcp::socket>::disconnect();
            stream_ = make_unique<tcp::socket>(std::move(socket));
            on_connect();
            start_accept();
        }
        else
        {
            if (ec != boost::asio::error::operation_aborted)
            {
                LOG(ERROR, LOG_TAG) << "Accept failed: " << ec.message() << "\n";
                // Wait before retrying to avoid busy loop on persistent error
                wait(reconnect_timer_, 1s, [this, self = shared_from_this()] { start_accept(); });
            }
        }
    });
}


void TcpStream::configure_socket(tcp::socket& socket)
{
    boost::system::error_code ec;
    socket.set_option(boost::asio::socket_base::keep_alive(keepalive_idle_ > 0), ec);
    if (ec)
        LOG(WARNING, LOG_TAG) << "Could not configure TCP keepalive: " << ec.message() << "\n";
#if defined(__linux__) || defined(__APPLE__) || defined(__FreeBSD__)
    if (!ec && keepalive_idle_ > 0)
    {
        auto set_option = [&socket](int option, int value)
        {
            if (::setsockopt(socket.native_handle(), IPPROTO_TCP, option, &value, sizeof(value)) != 0)
                LOG(WARNING, LOG_TAG) << "Could not configure TCP keepalive option " << option << "\n";
        };
#ifdef __APPLE__
        set_option(TCP_KEEPALIVE, keepalive_idle_);
#else
        set_option(TCP_KEEPIDLE, keepalive_idle_);
#endif
        set_option(TCP_KEEPINTVL, 5);
        set_option(TCP_KEEPCNT, 3);
    }
#endif
}


} // namespace streamreader
