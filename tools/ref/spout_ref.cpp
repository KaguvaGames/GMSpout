// A reference Spout program for the autotest: another process that uses only the official SDK's spoutDX class, the way
// OBS or a VJ program does. It proves GMSpout talks to real Spout programs and not only to itself.
//   spout_ref send <name> <w> <h> <seconds> [adapter]   sends the test pattern of the demo (vs_draw_pattern)
//   spout_ref recv <name> <seconds> [adapter]           receives and prints the four quarter-centre pixels
//   spout_ref list                                      prints every sender
#include "SpoutDX.h"

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <thread>
#include <vector>

using Clock = std::chrono::steady_clock;
static double since(Clock::time_point t) { return std::chrono::duration<double>(Clock::now() - t).count(); }

// top left, top right, bottom left, bottom right: r, g, b, a
static const unsigned char kPattern[4][4] = {{250, 10, 20, 255}, {30, 240, 40, 200}, {50, 60, 230, 128}, {200, 180, 160, 64}};

static bool open(spoutDX& s, int adapter)
{
    if (adapter >= 0 && !s.SetAdapter(adapter)) { std::printf("SetAdapter(%d) failed\n", adapter); return false; }
    if (!s.OpenDirectX11()) { std::printf("OpenDirectX11 failed\n"); return false; }
    char name[256] = {};
    s.GetAdapterName(s.GetAdapter(), name, 256);
    std::printf("adapter %d: %s\n", s.GetAdapter(), name);
    return true;
}

static int send(const char* name, unsigned w, unsigned h, double seconds, int adapter)
{
    spoutDX s;
    if (!open(s, adapter)) return 1;
    s.SetSenderName(name);
    s.SetSenderFormat(DXGI_FORMAT_B8G8R8A8_UNORM);
    std::vector<unsigned char> px(static_cast<size_t>(w) * h * 4);
    for (unsigned y = 0; y < h; ++y)
        for (unsigned x = 0; x < w; ++x)
        {
            const unsigned char* c = kPattern[(x >= w / 2 ? 1 : 0) + (y >= h / 2 ? 2 : 0)];
            unsigned char* p = &px[(static_cast<size_t>(y) * w + x) * 4];
            p[0] = c[2]; p[1] = c[1]; p[2] = c[0]; p[3] = c[3];
        }
    const auto t0 = Clock::now();
    int frames = 0, bad = 0;
    while (since(t0) < seconds)
    {
        if (s.SendImage(px.data(), w, h)) ++frames; else ++bad;
        if (frames == 1) { std::printf("sending \"%s\" %ux%u\n", s.GetName(), w, h); std::fflush(stdout); }
        std::this_thread::sleep_for(std::chrono::milliseconds(16));
    }
    std::printf("sent %d frames, %d failed\n", frames, bad);
    s.ReleaseSender();
    return 0;
}

static int recv(const char* name, double seconds, int adapter)
{
    spoutDX s;
    if (!open(s, adapter)) return 1;
    s.SetReceiverName(name);
    std::vector<unsigned char> px;
    const auto t0 = Clock::now();
    int frames = 0, good = 0, quiet = 0;
    unsigned w = 0, h = 0;
    while (since(t0) < seconds)
    {
        // the SDK's own loop: an update means a new size
        if (s.ReceiveImage(px.empty() ? nullptr : px.data(), w, h))
        {
            quiet = 0;
            if (s.IsUpdated() || w != s.GetSenderWidth() || h != s.GetSenderHeight())
            {
                w = s.GetSenderWidth();
                h = s.GetSenderHeight();
                px.assign(static_cast<size_t>(w) * h * 4, 0);
                std::printf("connected to \"%s\" %ux%u format %u\n", s.GetSenderName(), w, h, static_cast<unsigned>(s.GetSenderFormat()));
                std::fflush(stdout);
                continue;
            }
            if (!s.IsFrameNew()) { std::this_thread::sleep_for(std::chrono::milliseconds(4)); continue; }
            ++frames;
            int worst = 0;
            std::string got;
            const bool rgba = s.GetSenderFormat() == DXGI_FORMAT_R8G8B8A8_UNORM;
            for (int i = 0; i < 4; ++i)
            {
                const unsigned char* p = &px[(static_cast<size_t>(h * (1 + 2 * (i / 2)) / 4) * w + w * (1 + 2 * (i % 2)) / 4) * 4];
                const int c[4] = {rgba ? p[0] : p[2], p[1], rgba ? p[2] : p[0], p[3]};
                for (int k = 0; k < 4; ++k) worst = (std::max)(worst, std::abs(c[k] - kPattern[i][k]));
                char t[64];
                std::snprintf(t, sizeof t, "[%d %d %d %d] ", c[0], c[1], c[2], c[3]);
                got += t;
            }
            if (worst <= 1) ++good;
            if (frames == 5 || frames == 60)
            {
                std::printf("frame %d: %s worst %d, sender fps %.1f\n", frames, got.c_str(), worst, s.GetSenderFps());
                std::fflush(stdout);
            }
        }
        else if (w != 0 && ++quiet > 100) break;
        std::this_thread::sleep_for(std::chrono::milliseconds(8));
    }
    // the first frames can come before the staging textures hold a picture
    std::printf("%s: %d frames, %d with the right pixels\n", good > 30 && good >= frames - 4 ? "PASS" : "FAIL", frames, good);
    s.ReleaseReceiver();
    return 0;
}

int main(int argc, char** argv)
{
    const std::string mode = argc > 1 ? argv[1] : "";
    if (mode == "send" && argc >= 6)
        return send(argv[2], static_cast<unsigned>(std::atoi(argv[3])), static_cast<unsigned>(std::atoi(argv[4])), std::atof(argv[5]), argc > 6 ? std::atoi(argv[6]) : -1);
    if (mode == "recv" && argc >= 4) return recv(argv[2], std::atof(argv[3]), argc > 4 ? std::atoi(argv[4]) : -1);
    if (mode == "list")
    {
        spoutDX s;
        for (const auto& n : s.GetSenderList())
        {
            unsigned w = 0, h = 0;
            HANDLE hs = nullptr;
            DWORD f = 0;
            s.GetSenderInfo(n.c_str(), w, h, hs, f);
            std::printf("%s %ux%u format %lu\n", n.c_str(), w, h, f);
        }
        return 0;
    }
    std::printf("spout_ref send <name> <w> <h> <seconds> [adapter] | recv <name> <seconds> [adapter] | list\n");
    return 1;
}
