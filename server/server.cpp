// server.cpp
// Receives RTP packets, each carrying one self-contained FLAC-encoded frame,
// decodes them back to PCM, and plays the result through ALSA.

#include <iostream>
#include <vector>
#include <cstring>
#include <alsa/asoundlib.h>
#include <fstream>

#include <FLAC/stream_decoder.h>

#include <jrtplib3/rtpsession.h>
#include <jrtplib3/rtpsessionparams.h>
#include <jrtplib3/rtpipv4address.h>
#include <jrtplib3/rtpudpv4transmitter.h>
#include <jrtplib3/rtppacket.h>
#include <jrtplib3/rtptimeutilities.h>

using namespace std;

// Must match client.cpp / splitter.cpp
static const int SAMPLE_RATE = 44100;
static const int CHANNELS    = 2;

static vector<int16_t> pcmOut;

static const uint8_t *inputData;
static size_t inputSize;
static size_t inputOffset;

static FLAC__StreamDecoderReadStatus read_cb(
    const FLAC__StreamDecoder *,
    FLAC__byte buffer[],
    size_t *bytes,
    void *)
{
    size_t remaining = inputSize - inputOffset;

    if (remaining == 0)
    {
        *bytes = 0;
        return FLAC__STREAM_DECODER_READ_STATUS_END_OF_STREAM;
    }

    size_t toCopy = min(*bytes, remaining);
    memcpy(buffer, inputData + inputOffset, toCopy);

    inputOffset += toCopy;
    *bytes = toCopy;

    return FLAC__STREAM_DECODER_READ_STATUS_CONTINUE;
}

static FLAC__StreamDecoderWriteStatus write_cb(
    const FLAC__StreamDecoder *,
    const FLAC__Frame *frame,
    const FLAC__int32 *const buffer[],
    void *)
{
    size_t n = frame->header.blocksize;
    unsigned ch = frame->header.channels;

    for (size_t i = 0; i < n; i++)
    {
        for (unsigned c = 0; c < ch; c++)
            pcmOut.push_back((int16_t)buffer[c][i]);
    }

    return FLAC__STREAM_DECODER_WRITE_STATUS_CONTINUE;
}

static void meta_cb(const FLAC__StreamDecoder *, const FLAC__StreamMetadata *, void *) {}

static void err_cb(const FLAC__StreamDecoder *, FLAC__StreamDecoderErrorStatus status, void *)
{
    cerr << "FLAC decoder error: "
         << FLAC__StreamDecoderErrorStatusString[status] << endl;
}

int main(int argc, char *argv[])
{
    if (argc != 2)
    {
        cerr << "Usage: " << argv[0] << " <port>\n";
        return 1;
    }

    uint16_t port = atoi(argv[1]);

    // --- ALSA setup ---
    snd_pcm_t *pcm;
    if (snd_pcm_open(&pcm, "default", SND_PCM_STREAM_PLAYBACK, 0) < 0)
    {
        cerr << "Error opening ALSA playback device.\n";
        return 1;
    }

    if (snd_pcm_set_params(
            pcm,
            SND_PCM_FORMAT_S16_LE,
            SND_PCM_ACCESS_RW_INTERLEAVED,
            CHANNELS,
            SAMPLE_RATE,
            1,       // allow resampling
            500000   // 0.5 sec buffer
        ) < 0)
    {
        cerr << "ALSA set_params failed.\n";
        return 1;
    }

    // --- RTP setup ---
    RTPSessionParams sessParams;
    RTPUDPv4TransmissionParams transParams;

    sessParams.SetOwnTimestampUnit(1.0 / SAMPLE_RATE);
    transParams.SetPortbase(port);

    RTPSession session;
    int status = session.Create(sessParams, &transParams);
    if (status < 0)
    {
        cerr << "RTP session creation failed: "
             << RTPGetErrorString(status) << endl;
        return 1;
    }

    cout << "Server running on port " << port << "...\n";

    // Truncate any previous decoded.pcm so repeated runs don't append forever
    ofstream clearFile("decoded.pcm", ios::binary | ios::trunc);
    clearFile.close();

    while (true)
    {
        session.Poll();
        session.BeginDataAccess();

        if (session.GotoFirstSourceWithData())
        {
            do
            {
                RTPPacket *pkt;

                while ((pkt = session.GetNextPacket()) != nullptr)
                {
                    inputData = pkt->GetPayloadData();
                    inputSize = pkt->GetPayloadLength();
                    inputOffset = 0;

                    cout << "Received FLAC bytes = " << inputSize << endl;

                    pcmOut.clear();

                    FLAC__StreamDecoder *dec = FLAC__stream_decoder_new();

                    FLAC__StreamDecoderInitStatus initStatus =
                        FLAC__stream_decoder_init_stream(
                            dec,
                            read_cb,
                            nullptr, nullptr, nullptr, nullptr,
                            write_cb,
                            meta_cb,
                            err_cb,
                            nullptr
                        );

                    if (initStatus == FLAC__STREAM_DECODER_INIT_STATUS_OK)
                    {
                        FLAC__stream_decoder_process_until_end_of_stream(dec);
                    }
                    else
                    {
                        cerr << "FLAC decoder init failed\n";
                    }

                    FLAC__stream_decoder_finish(dec);
                    FLAC__stream_decoder_delete(dec);

                    cout << "Decoded PCM samples = " << pcmOut.size() << endl;

                    if (!pcmOut.empty())
                    {
                        ofstream out("decoded.pcm", ios::binary | ios::app);
                        out.write((char *)pcmOut.data(), pcmOut.size() * sizeof(int16_t));
                        out.close();

                        snd_pcm_sframes_t framesPerChannel = pcmOut.size() / CHANNELS;
                        int ret = snd_pcm_writei(pcm, pcmOut.data(), framesPerChannel);

                        if (ret < 0)
                        {
                            cerr << "ALSA error = " << snd_strerror(ret) << endl;
                            snd_pcm_prepare(pcm);
                        }
                    }

                    session.DeletePacket(pkt);
                }

            } while (session.GotoNextSourceWithData());
        }

        session.EndDataAccess();
        RTPTime::Wait(RTPTime(0, 5000));
    }

    snd_pcm_close(pcm);
    return 0;
}
