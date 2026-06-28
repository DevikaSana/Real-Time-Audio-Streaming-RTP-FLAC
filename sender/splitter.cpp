// splitter.cpp
// Reads a WAV file and splits the PCM payload into fixed-size frame files
// under ./frames/  (frame0000.pcm, frame0001.pcm, ...)
//
// Only supports 16-bit PCM WAV (audioFormat == 1, bitsPerSample == 16).

#include <iostream>
#include <fstream>
#include <vector>
#include <iomanip>
#include <sstream>
#include <cstdint>
#include <cstring>
#include <sys/stat.h>

using namespace std;

struct WAVHeader
{
    char     riff[4];
    uint32_t chunkSize;
    char     wave[4];

    char     fmt[4];
    uint32_t subChunk1Size;

    uint16_t audioFormat;
    uint16_t numChannels;

    uint32_t sampleRate;
    uint32_t byteRate;

    uint16_t blockAlign;
    uint16_t bitsPerSample;

    char     data[4];
    uint32_t dataSize;
};

// Number of PCM samples (per channel) placed in each frame file.
// Must match FRAME_SAMPLES in client.cpp.
static const size_t FRAME_SAMPLES = 1024;

int main(int argc, char *argv[])
{
    if (argc != 2)
    {
        cout << "Usage: " << argv[0] << " input.wav\n";
        return 1;
    }

    ifstream wav(argv[1], ios::binary);
    if (!wav)
    {
        cout << "Cannot open wav file\n";
        return 1;
    }

    WAVHeader hdr;
    wav.read((char *)&hdr, sizeof(hdr));

    if (strncmp(hdr.riff, "RIFF", 4) != 0 ||
        strncmp(hdr.wave, "WAVE", 4) != 0)
    {
        cout << "Invalid WAV file\n";
        return 1;
    }

    if (hdr.audioFormat != 1)
    {
        cout << "Only PCM WAV supported\n";
        return 1;
    }

    if (hdr.bitsPerSample != 16)
    {
        cout << "Only 16-bit WAV supported\n";
        return 1;
    }

    cout << "WAV info: " << hdr.numChannels << " channel(s), "
         << hdr.sampleRate << " Hz, " << hdr.bitsPerSample << "-bit\n";

    mkdir("frames", 0777);

    vector<int16_t> buffer(FRAME_SAMPLES * hdr.numChannels);

    int frameNo = 0;

    while (true)
    {
        wav.read((char *)buffer.data(), buffer.size() * sizeof(int16_t));

        streamsize bytesRead = wav.gcount();
        if (bytesRead <= 0)
            break;

        stringstream ss;
        ss << "frames/frame"
           << setw(6) << setfill('0') << frameNo++
           << ".pcm";

        ofstream out(ss.str(), ios::binary);
        out.write((char *)buffer.data(), bytesRead);
        out.close();

        cout << "Created " << ss.str()
             << " Size=" << bytesRead << " bytes\n";
    }

    wav.close();

    cout << "\nDone.\n";
    cout << "Total Frames: " << frameNo << endl;
    cout << "Channels: " << hdr.numChannels << endl;
    cout << "SampleRate: " << hdr.sampleRate << endl;

    return 0;
}
