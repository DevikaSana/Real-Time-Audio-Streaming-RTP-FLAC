// client.cpp
// Reads PCM frame files produced by splitter.cpp, FLAC-encodes each frame
// independently (each frame is a complete, self-contained FLAC stream),
// and sends the resulting FLAC bytes as a single RTP packet per frame.

#include <iostream>
#include <fstream>
#include <vector>
#include <sstream>
#include <iomanip>
#include <cstring>
#include <arpa/inet.h>
#include <unistd.h>

#include <FLAC/stream_encoder.h>

#include <jrtplib3/rtpsession.h>
#include <jrtplib3/rtpsessionparams.h>
#include <jrtplib3/rtpipv4address.h>
#include <jrtplib3/rtpudpv4transmitter.h>
#include <jrtplib3/rtptimeutilities.h>

using namespace std;

// Must match splitter.cpp / server.cpp
static const int SAMPLE_RATE   = 44100;
static const int CHANNELS      = 2;
static const int FRAME_SAMPLES = 1024;

static vector<uint8_t> flacBuffer;

static FLAC__StreamEncoderWriteStatus write_cb(
    const FLAC__StreamEncoder *,
    const FLAC__byte buffer[],
    size_t bytes,
    unsigned, unsigned, void *)
{
    flacBuffer.insert(flacBuffer.end(), buffer, buffer + bytes);
    return FLAC__STREAM_ENCODER_WRITE_STATUS_OK;
}

int main(int argc, char *argv[])
{
    if (argc != 4)
    {
        cerr << "Usage: " << argv[0] << " <total_frames> <server_ip> <port>\n";
        cerr << "Example:\n  ./client 11437 127.0.0.1 9000\n";
        return 1;
    }

    int totalFrames = atoi(argv[1]);
    uint32_t ip = ntohl(inet_addr(argv[2]));
    uint16_t port = atoi(argv[3]);

    RTPSessionParams sessParams;
    RTPUDPv4TransmissionParams transParams;

    sessParams.SetOwnTimestampUnit(1.0 / SAMPLE_RATE);
    sessParams.SetMaximumPacketSize(4096); // FLAC frames can exceed 1500B with short blocks
    transParams.SetPortbase(5000);

    RTPSession session;
    int status = session.Create(sessParams, &transParams);
    if (status < 0)
    {
        cerr << "RTP session creation failed: "
             << RTPGetErrorString(status) << endl;
        return 1;
    }

    session.AddDestination(RTPIPv4Address(ip, port));

    cout << "Client started\n";

    for (int f = 0; f < totalFrames; f++)
    {
        stringstream ss;
        ss << "frames/frame"
           << setw(6) << setfill('0') << f
           << ".pcm";

        ifstream in(ss.str(), ios::binary);
        if (!in)
        {
            cerr << "Cannot open " << ss.str() << ", skipping\n";
            continue;
        }

        vector<char> pcm((istreambuf_iterator<char>(in)), istreambuf_iterator<char>());
        in.close();

        if (pcm.empty())
            continue;

        // --- Encode this frame's PCM to FLAC ---
        flacBuffer.clear();

        FLAC__StreamEncoder *enc = FLAC__stream_encoder_new();

        FLAC__stream_encoder_set_channels(enc, CHANNELS);
        FLAC__stream_encoder_set_bits_per_sample(enc, 16);
        FLAC__stream_encoder_set_sample_rate(enc, SAMPLE_RATE);
        FLAC__stream_encoder_set_blocksize(enc, FRAME_SAMPLES);
        FLAC__stream_encoder_set_compression_level(enc, 5); // 8 is slow; 5 is a good real-time tradeoff
        FLAC__stream_encoder_set_verify(enc, false);        // verify adds CPU overhead, not needed in prod

        FLAC__StreamEncoderInitStatus initStatus = FLAC__stream_encoder_init_stream(
            enc,
            write_cb,
            nullptr, nullptr, nullptr, nullptr
        );

        if (initStatus != FLAC__STREAM_ENCODER_INIT_STATUS_OK)
        {
            cerr << "FLAC encoder init failed on frame " << f << endl;
            FLAC__stream_encoder_delete(enc);
            continue;
        }

        int16_t *pcm16 = (int16_t *)pcm.data();
        size_t sampleCount = pcm.size() / sizeof(int16_t); // total samples, all channels interleaved

        vector<FLAC__int32> samples(sampleCount);
        for (size_t i = 0; i < sampleCount; i++)
            samples[i] = pcm16[i];

        size_t framesPerChannel = sampleCount / CHANNELS;

        FLAC__stream_encoder_process_interleaved(
            enc,
            samples.data(),
            framesPerChannel
        );

        FLAC__stream_encoder_finish(enc);
        FLAC__stream_encoder_delete(enc);

        // --- Send the encoded FLAC bytes as one RTP packet ---
        int sendStatus = session.SendPacket(
            flacBuffer.data(),
            flacBuffer.size(),
            96,    // payload type (dynamic, application-defined: FLAC)
            false, // marker bit
            FRAME_SAMPLES // timestamp increment, in samples per channel
        );

        if (sendStatus < 0)
        {
            cerr << "Failed sending frame " << f
                 << " error: " << RTPGetErrorString(sendStatus) << endl;
        }
        else
        {
            cout << "Sent frame " << f
                 << " PCM bytes=" << pcm.size()
                 << " FLAC bytes=" << flacBuffer.size() << endl;
        }

        // Pace transmission to real time: FRAME_SAMPLES samples @ SAMPLE_RATE
        // 1024 samples / 44100 Hz = ~23.2 ms
        uint64_t microseconds = (uint64_t)FRAME_SAMPLES * 1000000ULL / SAMPLE_RATE;
        RTPTime::Wait(RTPTime(0, microseconds));
    }

    cout << "Streaming completed.\n";

    session.BYEDestroy(RTPTime(1, 0), "done", 0);
    return 0;
}
