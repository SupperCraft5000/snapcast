<div align="center">

![Snapcast: one server, the same music in every room](doc/img/hero.jpg)

**The same music in every room, perfectly in sync.**

[![Tests](https://github.com/SupperCraft5000/snapcast/actions/workflows/test.yml/badge.svg?branch=develop)](https://github.com/SupperCraft5000/snapcast/actions/workflows/test.yml)

[Installation](#installation) · [Quick start](#quick-start) · [Changes in this fork](#changes-in-this-fork) · [Configuration](#configuration) · [Control](#control) · [Apps and integrations](#apps-and-integrations) · [Documentation](#documentation)

</div>

> [!NOTE]
> This is an unofficial fork of [snapcast/snapcast](https://github.com/snapcast/snapcast) with additional bug fixes,
> see [Changes in this fork](#changes-in-this-fork) ([Deutsch](doc/fork.de.md)).
> Packages with these fixes are on the [release page of this fork](https://github.com/SupperCraft5000/snapcast/releases).
> Packages from other sources do not contain them.
> Please do not report problems with this version to the original project.

## What is Snapcast?

Snapcast turns your existing audio player into a multiroom system, similar to Sonos. It has two parts:

- **Snapserver** takes the audio from your player and sends it to the network. You need it once.
- **Snapclient** plays the audio. Run one in every room, for example on a Raspberry Pi with speakers.

All clients follow the clock of the server, the deviation is typically below 0.2 ms.

Snapcast doesn't play music on its own. It needs a source like [MPD](http://www.musicpd.org/), [Mopidy](https://www.mopidy.com/),
Spotify, AirPlay or a line-in. You can use several sources at once and group the rooms as you like.

![Overview: the Snapserver takes the audio of several sources and sends it to groups of rooms, controlled by browser, app or API](doc/img/overview.svg)

## Installation

### Packages of this fork

These packages contain the [additional fixes](#changes-in-this-fork). They are pre-releases.

**1. Download** the server, the client or both from the [release page](https://github.com/SupperCraft5000/snapcast/releases). The end of the file name shows the system:

| System | File |
|---|---|
| Debian 13 | `_trixie.deb` |
| Debian 12 | `_bookworm.deb` |
| Ubuntu 24.04 | `_noble.deb` |
| Windows, client only | `_windows_amd64.zip` |

`amd64` is for PCs, `arm64` for 64 bit ARM boards such as the Raspberry Pi 4 and 5 with a 64 bit system.
For Debian 13 there are also files with `with-pulse` or `with-pipewire` in the name, which add support for PulseAudio or PipeWire.

**2. Install** the downloaded files, here for Debian 13:

```bash
sudo apt install ./snapserver_*_trixie.deb
sudo apt install ./snapclient_*_trixie.deb
```

On Windows unpack the zip file and start `snapclient.exe tcp://<snapserver host>` in a terminal.

### Packages for other systems

These packages belong to the original project or the distributions and do not contain the additional fixes.

| System | How to install |
|---|---|
| Other versions of Debian, Ubuntu and Raspberry Pi OS | [Guide](doc/install.md#debian) |
| OpenWrt | [Guide](doc/install.md#openwrt) |
| Alpine Linux | [Guide](doc/install.md#alpine-linux) |
| Gentoo Linux | [Guide](doc/install.md#gentoo-linux) |
| Arch Linux | [Guide](doc/install.md#archlinux) |
| Void Linux | [Guide](doc/install.md#void-linux) |
| macOS and Linux with [Homebrew](https://brew.sh) | `brew install snapcast` |
| Android | [Snapdroid](https://github.com/snapcast/snapdroid/releases/latest), also on [Google Play](https://play.google.com/store/apps/details?id=de.badaix.snapcast) |

### Build from source

The [build guide](doc/build.md) covers
[Linux, FreeBSD and macOS](doc/build.md#build-snapclient-and-snapserver),
[Windows](doc/build.md#windows-vcpkg) (client only),
[Android](doc/build.md#android-cross-compile),
[OpenWrt](doc/build.md#openwrtlede-cross-compile),
[Buildroot](doc/build.md#buildroot-cross-compile) and
[webOS](doc/build.md#webos-cross-compile).

## Quick start

**1. Install** the server on the machine that has the music, and a client in every room, see [Installation](#installation).
The clients find the server in the local network on their own.

**2. Test it.** Turn the volume down first, this plays loud noise on all clients. Stop it with <kbd>Ctrl</kbd>+<kbd>C</kbd>:

```bash
cat /dev/urandom > /tmp/snapfifo
```

**3. Connect your player.** The [player setup guide](doc/player_setup.md) shows how to send its audio to Snapserver.

**4. Control it.** Open `http://<snapserver host>:1780` in a browser to set volumes and group rooms.

<details>
<summary><b>No sound?</b></summary>

- Raise the volume of the client with `alsamixer`.
- If the client doesn't find the server, pass the address: `snapclient tcp://<snapserver host>:1704`
- On a Raspberry Pi you might have to switch the audio output to the 3.5 mm jack:

  ```bash
  # The last number is the audio output with 1 being the 3.5 jack, 2 being HDMI and 0 being auto.
  amixer cset numid=3 1
  ```

- Let the server play a WAV file. Add this to `/etc/snapserver.conf` and restart the server:

  ```ini
  [stream]
  source = file:///home/user/Musik/Some%20wave%20file.wav?name=test
  ```

- To set up Wi-Fi on a Raspberry Pi, follow this [guide](https://www.raspberrypi.org/documentation/configuration/wireless/wireless-cli.md).

</details>

## Changes in this fork

Based on the `develop` branch of Snapcast (2 December 2026). The changes run on one Debian 13 server with Music Assistant, most other combinations are only covered by the automatic tests.

The most important ones:

- **Settings:** they survive a power cut, and saving them no longer stops the music
- **Reconnecting:** clients recover from gaps, lost audio devices and restarts of the server
- **IPv6:** works for the server, the client and TCP sources
- **PipeWire, PulseAudio and AirPlay:** many fixes, e.g. for 24 bit, pauses and Shairport Sync 5
- **New:** HTTPS, client names and volumes at the start, playback control for Music Assistant

| Power cut | Slow disk | IPv6 |
|---|---|---|
| ![Settings survive a power cut](doc/img/power.jpg) | ![Saving no longer stops the music](doc/img/disk.jpg) | ![Ready for IPv6](doc/img/ipv6.jpg) |

<details>
<summary><b>All fixes and new features, with links to the issues</b></summary>

| Problem | Fix | Issue |
|---|---|---|
| After a power loss `server.json` can be empty, all clients start with 100 % volume | The file is written completely, then swapped. If it cannot be swapped (e.g. a single file mounted into a container), it is overwritten as before | [#1569](https://github.com/snapcast/snapcast/issues/1569) |
| A slow disk stops audio and time sync for all clients while the settings are saved | The settings are saved in a separate thread, status requests don't trigger a save | [#1570](https://github.com/snapcast/snapcast/issues/1570) |
| `tcp://[::1]:1704` is not understood | IPv6 addresses in square brackets are supported | [#1472](https://github.com/snapcast/snapcast/issues/1472) |
| A TCP stream cannot listen on `[::]` | Same fix, e.g. `tcp://[::]:4953?name=test&mode=server` | [#1198](https://github.com/snapcast/snapcast/issues/1198) |
| The Windows client crashes when connected via IPv6 | The MAC address is also found for IPv6 | [#1581](https://github.com/snapcast/snapcast/issues/1581) |
| The Windows client exits when the audio device disappears, e.g. on standby or when the screen turns off | The audio device is opened again | [#856](https://github.com/snapcast/snapcast/issues/856) |
| A client that reconnects after a crash ignores volume and stream changes | Changes are sent to every connection of the client, dead ones are dropped after about 20 s | [#1575](https://github.com/snapcast/snapcast/issues/1575), [PR 1576](https://github.com/snapcast/snapcast/pull/1576) by @CarlosDerSeher |
| The client hangs on exit or stream change with PipeWire | The PipeWire loop is stopped explicitly | [#1516](https://github.com/snapcast/snapcast/issues/1516) |
| 24 bit streams are played wrong with PipeWire | The correct format is announced | [PR 1550](https://github.com/snapcast/snapcast/pull/1550) by @dschrempf |
| AirPlay is only noise with Shairport Sync 5 | `sampleformat` can be set for AirPlay sources | [#1545](https://github.com/snapcast/snapcast/issues/1545) |
| TCP client sources need an IP address | Host names work, too | [#1119](https://github.com/snapcast/snapcast/issues/1119), [#1052](https://github.com/snapcast/snapcast/issues/1052) |
| Ended `process` sources stay as zombies | They are cleaned up, and killed if they don't exit | [#1547](https://github.com/snapcast/snapcast/issues/1547), [PR 1548](https://github.com/snapcast/snapcast/pull/1548) by @ettom |
| librespot always logs verbosely | `params=--quiet` works | [#1292](https://github.com/snapcast/snapcast/issues/1292) |
| Password checks leak timing information | Constant-time comparison | [#1469](https://github.com/snapcast/snapcast/issues/1469), [PR 1573](https://github.com/snapcast/snapcast/pull/1573) by @olorin |
| The service doesn't start after switching from the Debian package | The package corrects the owner of the data directory | [#1253](https://github.com/snapcast/snapcast/issues/1253) |
| The client crashes when PulseAudio disconnects, e.g. after standby | PulseAudio is shut down in the right order | [#1489](https://github.com/snapcast/snapcast/issues/1489), [PR 1542](https://github.com/snapcast/snapcast/pull/1542) by @BrianHeeseIs |
| Playback is out of sync after the server restarts | The client discards old clock samples when reconnecting | [PR 1572](https://github.com/snapcast/snapcast/pull/1572) by @Carl-Maxwell |
| ALSA playback doesn't recover from gaps in the stream | Short gaps are filled with silence, the device is reopened after errors | [#1555](https://github.com/snapcast/snapcast/issues/1555), [PR 1556](https://github.com/snapcast/snapcast/pull/1556) by @NaturalDevCR |
| A TCP source is blocked if the sender disappears | The newest connection replaces the previous one, dead ones are detected | [#1480](https://github.com/snapcast/snapcast/issues/1480), [#1553](https://github.com/snapcast/snapcast/issues/1553), [PR 1481](https://github.com/snapcast/snapcast/pull/1481) by @NaturalDevCR |
| Paused PipeWire sources are still shown as playing | They are set to idle | [PR 1537](https://github.com/snapcast/snapcast/pull/1537) by @CirrusNeptune |
| The server can crash when a stream with a control script is removed, e.g. by Music Assistant | The control script is stopped completely first | [PR 1588](https://github.com/snapcast/snapcast/pull/1588) |
| Closed control connections are logged as errors, without saying whose they were | The log names the address of the other side, a normal disconnect is no longer an error | [#1566](https://github.com/snapcast/snapcast/issues/1566), [PR 1567](https://github.com/snapcast/snapcast/pull/1567) by @NaturalDevCR |
| With PipeWire the sound card never goes to sleep | The client suspends the stream after 5 s without audio, `idle_threshold_ms` changes the time | [PR 1526](https://github.com/snapcast/snapcast/pull/1526) by @jagerman |
| With PulseAudio and `--mixer hardware` the client plays with the previous volume after a break, or stays silent after unmuting | The client sets the current volume when it reconnects. Mute uses the mute switch of PulseAudio and no longer the volume 0 | [#1512](https://github.com/snapcast/snapcast/issues/1512), [#1161](https://github.com/snapcast/snapcast/issues/1161) |
| With bluealsa and `--mixer hardware` the client crashes or ignores volume changes on the device | Mixers with several event sources are supported | [#1317](https://github.com/snapcast/snapcast/issues/1317) |
| PipeWire sources lose the audio when the player skips a track or is paused, or when PipeWire is restarted | The node is not paused, the time is reset after gaps, and the stream reconnects | [PR 1505](https://github.com/snapcast/snapcast/pull/1505) by @delacor |
| PipeWire sources with 24 bit are read with the wrong format | The format with 4 bytes per sample is announced, as in the client | |
| `chunk_ms` has no effect, sources are always read in chunks of 20 ms | The configured value is used (10 to 200 ms, at most a quarter of `buffer`) | [#1605](https://github.com/snapcast/snapcast/issues/1605) by @CarlosDerSeher |
| All clients jump audibly if the audio of a source is a bit late, although their buffer is full | Up to 50 ms are caught up without moving the timestamps | [#1604](https://github.com/snapcast/snapcast/issues/1604) by @CarlosDerSeher |

**New features**

| Feature | How to use it | Issue |
|---|---|---|
| Name a client when starting it | `snapclient --hostID Kitchen`, a name set in the app takes precedence | [#1283](https://github.com/snapcast/snapcast/issues/1283), [PR 1579](https://github.com/snapcast/snapcast/pull/1579) by @NaturalDevCR |
| Initial volume per client | `snapclient --initial-volume 30`, used if the server doesn't know the client yet | [#1288](https://github.com/snapcast/snapcast/issues/1288) |
| Change the volume in steps | `"volume":{"delta":-5}` in [`Client.SetVolume`](doc/json_rpc_api/control.md#clientsetvolume) | [#626](https://github.com/snapcast/snapcast/issues/626) |
| Track position and duration for AirPlay | Works automatically | [PR 1557](https://github.com/snapcast/snapcast/pull/1557) by @olekristensen |
| HTTPS with an automatically created or your own certificate | [Setup](doc/configuration.md#https) | |
| Music Assistant with your own Snapserver: title, cover and playback control | [Setup](doc/player_setup.md#music-assistant) | |
| Rename streams | [`Stream.SetName`](doc/json_rpc_api/control.md#streamsetname) | |
| MPD: select a partition | `meta_mpd.py --partition=<name>` | [#1522](https://github.com/snapcast/snapcast/issues/1522), [PR 1525](https://github.com/snapcast/snapcast/pull/1525) by @davidgrillwatson |
| MPD: covers from your own music collection | Works automatically, the internet is only searched if there is none | [#1529](https://github.com/snapcast/snapcast/issues/1529) |
| TCP sources: packed 24 bit audio, e.g. from ffmpeg | [`packed_s24le=true`](doc/configuration.md#tcp-server) | [#1518](https://github.com/snapcast/snapcast/issues/1518), idea from [PR 1532](https://github.com/snapcast/snapcast/pull/1532) by @rwjack |
| Quiet passages don't switch the source to idle | [`silence_threshold=<ms>`](doc/configuration.md#sources), separate from `idle_threshold` | [PR 1291](https://github.com/snapcast/snapcast/pull/1291) by @skeller |
| PipeWire client: set your own properties, e.g. the name of the node | [`--player pipewire:property=<key>=<value>`](doc/client/pipewire_player.md#player-parameters) | [#1456](https://github.com/snapcast/snapcast/issues/1456), [PR 1511](https://github.com/snapcast/snapcast/pull/1511) by @carlos-sarmiento |

</details>

### Contributors

This fork does not collect donations. If you like Snapcast, you can support Johannes Pohl, the developer of the original project, via [PayPal](https://www.paypal.me/badaix).

Thank you to everyone whose work is part of this fork:

- **Original project:** [Johannes Pohl](https://github.com/badaix) and [all contributors of Snapcast](https://github.com/snapcast/snapcast/graphs/contributors)
- **Code:** [NaturalDevCR](https://github.com/NaturalDevCR) ([PR 1481](https://github.com/snapcast/snapcast/pull/1481), [PR 1556](https://github.com/snapcast/snapcast/pull/1556), [PR 1579](https://github.com/snapcast/snapcast/pull/1579), [PR 1567](https://github.com/snapcast/snapcast/pull/1567)), [BrianHeeseIs](https://github.com/BrianHeeseIs) ([PR 1542](https://github.com/snapcast/snapcast/pull/1542)), [Carl-Maxwell](https://github.com/Carl-Maxwell) ([PR 1572](https://github.com/snapcast/snapcast/pull/1572)), [CarlosDerSeher](https://github.com/CarlosDerSeher) ([PR 1576](https://github.com/snapcast/snapcast/pull/1576), patch in [#1605](https://github.com/snapcast/snapcast/issues/1605), analysis in [#1604](https://github.com/snapcast/snapcast/issues/1604)), [CirrusNeptune](https://github.com/CirrusNeptune) ([PR 1537](https://github.com/snapcast/snapcast/pull/1537)), [davidgrillwatson](https://github.com/davidgrillwatson) ([PR 1525](https://github.com/snapcast/snapcast/pull/1525)), [dschrempf](https://github.com/dschrempf) ([PR 1550](https://github.com/snapcast/snapcast/pull/1550)), [ettom](https://github.com/ettom) ([PR 1548](https://github.com/snapcast/snapcast/pull/1548)), [olekristensen](https://github.com/olekristensen) ([PR 1557](https://github.com/snapcast/snapcast/pull/1557)), [olorin](https://github.com/olorin) ([PR 1573](https://github.com/snapcast/snapcast/pull/1573))
- **Troubleshooting:** [ronluna](https://github.com/ronluna) found the cause and the fix of the PipeWire hang ([#1516](https://github.com/snapcast/snapcast/issues/1516)), [zagi988](https://github.com/zagi988) the decisive error code of the Windows crash ([#856](https://github.com/snapcast/snapcast/issues/856)), [borine](https://github.com/borine) the cause of the missing volume changes with bluealsa ([#1317](https://github.com/snapcast/snapcast/issues/1317))
- **Reports and ideas:** [alexyao2015](https://github.com/alexyao2015) ([#1472](https://github.com/snapcast/snapcast/issues/1472)), [b2ag](https://github.com/b2ag) ([#1198](https://github.com/snapcast/snapcast/issues/1198)), [Cabanon](https://github.com/Cabanon) ([#1455](https://github.com/snapcast/snapcast/issues/1455)), [cbrenberg](https://github.com/cbrenberg) ([#1545](https://github.com/snapcast/snapcast/issues/1545)), [chatziko](https://github.com/chatziko) ([#1161](https://github.com/snapcast/snapcast/issues/1161)), [dschrempf](https://github.com/dschrempf) ([#1516](https://github.com/snapcast/snapcast/issues/1516)), [emiham](https://github.com/emiham) ([#1529](https://github.com/snapcast/snapcast/issues/1529)), [gerroon](https://github.com/gerroon) ([#856](https://github.com/snapcast/snapcast/issues/856)), [Jacob-Bishop](https://github.com/Jacob-Bishop) ([#1283](https://github.com/snapcast/snapcast/issues/1283)), [leodurandfr](https://github.com/leodurandfr) ([#1570](https://github.com/snapcast/snapcast/issues/1570)), [Matthijsy](https://github.com/Matthijsy) ([#1317](https://github.com/snapcast/snapcast/issues/1317)), [MichaelUray](https://github.com/MichaelUray) ([#1253](https://github.com/snapcast/snapcast/issues/1253)), [mill1000](https://github.com/mill1000) ([#1288](https://github.com/snapcast/snapcast/issues/1288)), [Mohamed-Goma-MG](https://github.com/Mohamed-Goma-MG) ([#1535](https://github.com/snapcast/snapcast/issues/1535)), [ncsufan8628](https://github.com/ncsufan8628) ([#1292](https://github.com/snapcast/snapcast/issues/1292)), [niklasdoerfler](https://github.com/niklasdoerfler) ([#1046](https://github.com/snapcast/snapcast/issues/1046)), [Omar007](https://github.com/Omar007) ([#1119](https://github.com/snapcast/snapcast/issues/1119)), [Orestos](https://github.com/Orestos) ([#1568](https://github.com/snapcast/snapcast/issues/1568)), [rettier-claudi](https://github.com/rettier-claudi) ([#1569](https://github.com/snapcast/snapcast/issues/1569)), [rugarci](https://github.com/rugarci) ([#626](https://github.com/snapcast/snapcast/issues/626)), [Ryoya15](https://github.com/Ryoya15) ([#1581](https://github.com/snapcast/snapcast/issues/1581)), [skyslasher](https://github.com/skyslasher) ([#1045](https://github.com/snapcast/snapcast/issues/1045)), [skytux](https://github.com/skytux) ([#1553](https://github.com/snapcast/snapcast/issues/1553)), [tremby](https://github.com/tremby) ([#1489](https://github.com/snapcast/snapcast/issues/1489), [#1512](https://github.com/snapcast/snapcast/issues/1512)), [typhoon2099](https://github.com/typhoon2099) ([#1052](https://github.com/snapcast/snapcast/issues/1052)), [yangsongx](https://github.com/yangsongx) ([#995](https://github.com/snapcast/snapcast/issues/995)), [jagerman](https://github.com/jagerman) ([PR 1526](https://github.com/snapcast/snapcast/pull/1526)), [rwjack](https://github.com/rwjack) ([PR 1532](https://github.com/snapcast/snapcast/pull/1532)), [wormhoudt](https://github.com/wormhoudt) ([#1518](https://github.com/snapcast/snapcast/issues/1518)), [delacor](https://github.com/delacor) ([PR 1505](https://github.com/snapcast/snapcast/pull/1505)), [skeller](https://github.com/skeller) ([PR 1291](https://github.com/snapcast/snapcast/pull/1291)), [carlos-sarmiento](https://github.com/carlos-sarmiento) ([PR 1511](https://github.com/snapcast/snapcast/pull/1511))

## Configuration

| | Settings | Command line arguments | Help |
|---|---|---|---|
| **Server** | `/etc/snapserver.conf` | `/etc/default/snapserver` | `man snapserver` or `snapserver -h` |
| **Client** | none | `/etc/default/snapclient` | `man snapclient` or `snapclient -h` |

### Server: audio sources

Every `source` line in the `[stream]` section of `/etc/snapserver.conf` adds an audio source:

```ini
[stream]
source = pipe:///tmp/snapfifo?name=Radio&sampleformat=48000:16:2&codec=flac
source = file:///home/user/Musik/Some%20wave%20file.wav?name=File
```

| Source | Reads audio from |
|---|---|
| [pipe](doc/configuration.md#pipe) | a named pipe, works with most players |
| [librespot](doc/configuration.md#librespot) | Spotify, launches librespot |
| [airplay](doc/configuration.md#airplay) | AirPlay, launches shairport-sync |
| [alsa](doc/configuration.md#alsa) | an ALSA device, e.g. line-in or microphone |
| [pipewire](doc/configuration.md#pipewire) | PipeWire |
| [jack](doc/configuration.md#jack) | a Jack server |
| [tcp](doc/configuration.md#tcp-server) | a TCP socket, as server or client |
| [process](doc/configuration.md#process) | the output of any program |
| [file](doc/configuration.md#file) | a file with PCM audio |
| [meta](doc/configuration.md#meta) | other sources, combined into one |

The audio is sent with one of these codecs:

| Codec | Quality |
|---|---|
| **FLAC** (default) | lossless, compressed |
| **PCM** | lossless, uncompressed |
| **Opus** | lossy, low latency |
| **Vorbis** | lossy |

### Client: audio output

The client picks a suitable audio output for your system. These options change it:

| Option | Meaning |
|---|---|
| `--list` or `-l` | list the available sound devices |
| `--soundcard <index or name>` or `-s` | select a sound device |
| `--player <name>` | select the audio backend, see below |
| `--player <name>:?` | list the options of a backend |
| `--sampleformat 48000:16:*` | resample, e.g. for sound cards that only support 48 kHz |

<details>
<summary><b>All audio backends and their parameters</b></summary>

Parameters are appended to the name, e.g. `--player alsa:buffer_time=100`.

| Backend   | OS      | Description  | Parameters |
| --------- | ------- | ------------ | ---------- |
| alsa      | Linux   | ALSA | `buffer_time=<total buffer size [ms]>` (default 80, min 10)<br>`fragments=<number of buffers>` (default 4, min 2) |
| pulse     | Linux   | PulseAudio | `buffer_time=<buffer size [ms]>` (default 100, min 10)<br>`server=<PulseAudio server>` - default not-set: use the default server<br>`property=<key>=<value>` set PA property, can be used multiple times (default `media.role=music`)<br>`idle_threshold_ms=<time [ms]>` disconnect after this time without audio (default 5000, 0: never) |
| pipewire  | Linux   | [PipeWire](doc/client/pipewire_player.md) | `buffer_time=<total buffer size [ms]>` (default not set: PipeWire decides, min 10)<br>`idle_threshold_ms=<time [ms]>` suspend the stream after this time without audio (default 5000, 0: never)<br>`property=<key>=<value>` set a property of the stream, can be used multiple times |
| oboe      | Android | Oboe, using OpenSL ES on Android 4.1 and AAudio on 8.1 | |
| opensl    | Android | OpenSL ES | |
| coreaudio | macOS   | Core Audio | |
| wasapi    | Windows | Windows Audio Session API | |
| sdl2      | All     | SDL2 Audio (fallback, assumes constant latency) | |
| file      | All     | Write audio to file | `filename=<filename>` (`<filename>` = `stdout`, `stderr`, `null` or a filename)<br>`mode=[w\|a]` (`w`: write (discarding the content), `a`: append (keeping the content)) |

</details>

### Connect your player

The [player setup guide](doc/player_setup.md) has instructions for
[MPD](doc/player_setup.md#mpd),
[Mopidy](doc/player_setup.md#mopidy),
[Spotify](doc/player_setup.md#spotify),
[AirPlay](doc/player_setup.md#airplay),
[PlexAmp](doc/player_setup.md#plexamp),
[VLC](doc/player_setup.md#vlc),
[mpv](doc/player_setup.md#mpv),
[MPlayer](doc/player_setup.md#mplayer),
[FFmpeg](doc/player_setup.md#ffmpeg),
[Alsa](doc/player_setup.md#alsa),
[PulseAudio](doc/player_setup.md#pulseaudio),
[line-in](doc/player_setup.md#line-in) and
[any other program](doc/player_setup.md#process).

[Volumio](https://volumio.org/) and [RuneAudio](http://www.runeaudio.com/) are based on MPD.

## Control

Set volumes, mute and rename clients, group rooms and choose what they play.

**In the browser:** The packages of this fork come with a [new interface for Snapweb](https://github.com/SupperCraft5000/snapweb),
the original project with [Snapweb](https://github.com/snapcast/snapweb).
Open `http://<snapserver host>:1780`, or `https://<snapserver host>:1788` if [HTTPS](doc/configuration.md#https) is configured.

![Snapweb on three phones](https://raw.githubusercontent.com/SupperCraft5000/snapweb/eigener-release/doc/img/hero.jpg)

**On Android:** [Snapdroid](https://github.com/snapcast/snapdroid) controls the rooms and is a client itself.

![Snapcast for Android](doc/snapcast_android_scaled.png)

**From your own programs:** Use the [JSON-RPC API](doc/json_rpc_api/control.md) over TCP, HTTP(S) or Websockets.

## Apps and integrations

These projects are made by the community:

| Project | What it does |
|---|---|
| [Home Assistant](https://home-assistant.io/components/media_player.snapcast/) | Control Snapcast from Home Assistant |
| [Music Assistant](https://www.music-assistant.io) | Manages local music and streaming services, plays on Snapcast clients. [Setup with your own Snapserver](doc/player_setup.md#music-assistant) |
| [Domoticz plugin](https://github.com/akamming/domoticz-snapcast) | Control Snapcast from [Domoticz](https://domoticz.com/) |
| [FHEM module](https://forum.fhem.de/index.php/topic,62389.0.html) | Control Snapcast from [FHEM](https://fhem.de/fhem.html), by @unimatrix27 |
| [Snap.Net](https://github.com/stijnvdb88/snap.net) | Control and player for Windows, also runs on Android, limited support for iOS |
| [Snapclient for ESP32](https://github.com/CarlosDerSeher/snapclient) | Small, low-power client for ESP32 microcontrollers |
| [HydraPlay](https://github.com/mariolukas/HydraPlay) | Web interface for Snapcast with multiple Mopidy instances |
| [snapcast-volume-ui](https://github.com/atoomic/snapcast-volume-ui) | Web interface for the volume of each client, by @atoomic |
| [snapcastr](https://github.com/xkonni/snapcastr) | Web interface in Python, based on [python-snapcast](https://github.com/happyleavesaoc/python-snapcast) |
| [snapcast-websockets-ui](https://github.com/derglaus/snapcast-websockets-ui) | Web interface, runs in the browser, needs [websockify](https://github.com/novnc/websockify) |
| [snapmixer](https://github.com/tremby/snapmixer) | Volume control in the terminal |

## How does it work?

```mermaid
flowchart LR
    P[Audio player] --> S[Snapserver]
    S -- network --> A[Snapclient<br>living room] --> LA[Speakers]
    S -- network --> B[Snapclient<br>kitchen] --> LB[Speakers]
```

1. The server splits the audio into small chunks, encodes them and adds the current time.
2. The chunks are sent to the clients over TCP. Each client continuously compares its clock with the server.
3. The client decodes the chunks, keeps them in a buffer and plays them at exactly the right time.
4. Small deviations are corrected by removing or duplicating single samples. At 48 kHz a sample lasts about 0.02 ms.

The details are described in the [binary protocol](doc/binary_protocol.md).

## Documentation

- [Install packages](doc/install.md)
- [Build from source](doc/build.md)
- [Configure sources and HTTPS](doc/configuration.md)
- [Set up audio players](doc/player_setup.md)
- [JSON-RPC API](doc/json_rpc_api/control.md)
- [Binary protocol](doc/binary_protocol.md)
- [Changelog](changelog.md)

<details>
<summary><b>Roadmap to v1.0</b></summary>

- [X] **Remote control** JSON-RPC API to change client latency, volume, zone,...
- [X] **Android client** JSON-RPC client and Snapclient
- [X] **Streams** Support multiple streams
- [X] **Debian packages** prebuild deb packages
- [X] **Endian** independent code
- [X] **OpenWrt** port Snapclient to OpenWrt
- [X] **Hi-Res audio** support (like 96kHz 24bit)
- [X] **Groups** support multiple Groups of clients ("Zones")
- [X] **Ports** Snapclient for Windows, Mac OS X,...
- [X] **JSON-RPC** Possibility to add, remove, rename streams
- [X] **Protocol specification** [Snapcast binary streaming protocol](doc/binary_protocol.md), [JSON-RPC protocol](doc/json_rpc_api/control.md)

</details>

## Help wanted

This fork depends on one person at the moment, so we are looking for **maintainers and testers**. You don't need to know everything, testing packages helps, too.

All code has to pass automatic tests and a security check, and is reviewed before it's added. This applies to maintainers as well. [How to join and all rules](MAINTAINERS.md)

## License

[GNU GPL 3](LICENSE), like the original project by Johannes Pohl.
