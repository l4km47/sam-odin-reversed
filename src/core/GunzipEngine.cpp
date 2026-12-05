#include "GunzipEngine.h"

#include <cerrno>
#include <cstring>
#include <fcntl.h>
#include <io.h>
#include <sys/stat.h>

namespace odin {

namespace {
constexpr int kGunzipCanceledCode = -10;
} // namespace

void GunzipJob::ResetProgress() {
    m_bytesRead = 0;
    m_lastPercent = -1;
}

void GunzipJob::UpdateProgress(uint64_t bytesReadDelta) {
    m_bytesRead += bytesReadDelta;
    int percent = 0;
    if (m_fileSize > 0) {
        uint64_t pct64 = (m_bytesRead * 100ull) / m_fileSize;
        if (pct64 > 100ull) {
            pct64 = 100ull;
        }
        percent = static_cast<int>(pct64);
    }
    if (m_lastPercent != percent) {
        m_lastPercent = percent;
        if (m_onProgress) {
            m_onProgress(percent);
        }
    }
}

unsigned GunzipJob::ReadChunk(void* inDesc, unsigned char** outBuf) {
    auto* inState = static_cast<InputState*>(inDesc);
    uint8_t* dst = inState->buffer;
    *outBuf = dst;
    unsigned total = 0;
    int got = 0;

    do {
        if (inState->job && inState->job->m_cancelFlag && inState->job->m_cancelFlag->load()) {
            return 0;
        }
        unsigned want = 0x8000u - total;
        if (want > 0x4000u) {
            want = 0x4000u;
        }
        got = _read(inState->fd, dst, want);
        if (got == -1) {
            if (inState->job) {
                inState->job->UpdateProgress(0);
            }
            return 0;
        }
        dst += got;
        total += static_cast<unsigned>(got);
    } while (got != 0 && total < 0x8000u);

    if (inState->job) {
        inState->job->UpdateProgress(total);
    }
    return total;
}

int GunzipJob::WriteChunk(void* outDesc, unsigned char* buf, unsigned len) {
    auto* outState = static_cast<OutputState*>(outDesc);
    if (outState->doCrc) {
        outState->crc = crc32(outState->crc, buf, len);
        outState->totalOut += len;
    }
    if (outState->fd == -1) {
        return 0;
    }
    while (len > 0) {
        unsigned chunk = (len > 0x4000u) ? 0x4000u : len;
        int written = _write(outState->fd, buf, chunk);
        if (written == -1) {
            return 1;
        }
        buf += written;
        len -= static_cast<unsigned>(written);
    }
    return 0;
}

int GunzipJob::NextByte(unsigned& availIn, const uint8_t*& nextIn, InputState* inState) {
    if (availIn == 0) {
        uint8_t* ptr = nullptr;
        availIn = ReadChunk(inState, &ptr);
        nextIn = ptr;
    }
    if (availIn == 0) {
        return -1;
    }
    --availIn;
    return *nextIn++;
}

int GunzipJob::UnLzw(unsigned availIn, const uint8_t* nextIn, InputState* inState, int outFd, z_stream* strm) {
    OutputState outState{ outFd, 0, 0, 0 };

    int flags = NextByte(availIn, nextIn, inState);
    if (flags == -1) {
        return Z_BUF_ERROR;
    }
    if ((flags & 0x60) != 0) {
        strm->msg = const_cast<char*>("unknown lzw flags set");
        return Z_DATA_ERROR;
    }

    int maxBits = flags & 0x1F;
    if (maxBits < 9 || maxBits > 16) {
        strm->msg = const_cast<char*>("lzw bits out of range");
        return Z_DATA_ERROR;
    }
    if (maxBits == 9) {
        maxBits = 10;
    }

    int bits = 9;
    unsigned mask = 511;
    unsigned end = (flags & 0x80) ? 256u : 255u;

    int code = NextByte(availIn, nextIn, inState);
    if (code == -1) {
        return Z_OK;
    }
    unsigned prev = static_cast<unsigned>(code);
    uint8_t finalChar = static_cast<uint8_t>(code);

    int bitByte = NextByte(availIn, nextIn, inState);
    if (bitByte == -1) {
        return Z_BUF_ERROR;
    }
    if ((bitByte & 1) != 0) {
        strm->msg = const_cast<char*>("invalid lzw code");
        return Z_DATA_ERROR;
    }

    unsigned bitbuf = static_cast<unsigned>(bitByte) >> 1;
    int bitsLeft = 7;
    unsigned mark = 7;

    m_outBuf[0] = static_cast<uint8_t>(code);
    unsigned outIdx = 1;
    unsigned stackPos = 0;

    for (;;) {
        if (m_cancelFlag && m_cancelFlag->load()) {
            return kGunzipCanceledCode;
        }
        if (end >= mask && bits < maxBits) {
            bitsLeft = 0;
            bitbuf = 0;
            if (mark > availIn) {
                mark -= availIn;
                uint8_t* ptr = nullptr;
                availIn = ReadChunk(inState, &ptr);
                nextIn = ptr;
                int b = NextByte(availIn, nextIn, inState);
                if (b != -1) {
                    --mark;
                    if (mark <= availIn) {
                        availIn -= mark;
                        nextIn += mark;
                    } else {
                        availIn = 0;
                    }
                }
            } else {
                availIn -= mark;
                nextIn += mark;
            }
            mark = 0;
            ++bits;
            mask = (mask << 1) + 1;
        }

        if (mark == 0) {
            mark = static_cast<unsigned>(bits);
        }

        int b0 = NextByte(availIn, nextIn, inState);
        if (b0 == -1) {
            break;
        }
        unsigned tmp = bitbuf + (static_cast<unsigned>(b0) << bitsLeft);
        int gotBits = bitsLeft + 8;
        --mark;

        unsigned lastByte = static_cast<unsigned>(b0);
        if (bits > gotBits) {
            int b1 = NextByte(availIn, nextIn, inState);
            if (b1 == -1) {
                return Z_BUF_ERROR;
            }
            lastByte = static_cast<unsigned>(b1);
            tmp += lastByte << gotBits;
            gotBits += 8;
            --mark;
        }

        unsigned cur = tmp & mask;
        bitsLeft = gotBits - bits;
        bitbuf = lastByte >> (8 - bitsLeft);

        if (cur == 256 && (flags & 0x80) != 0) {
            bitsLeft = 0;
            bitbuf = 0;
            if (mark > availIn) {
                mark -= availIn;
                uint8_t* ptr = nullptr;
                availIn = ReadChunk(inState, &ptr);
                nextIn = ptr;
                int b = NextByte(availIn, nextIn, inState);
                if (b != -1) {
                    --mark;
                    if (mark <= availIn) {
                        availIn -= mark;
                        nextIn += mark;
                    } else {
                        availIn = 0;
                    }
                }
            } else {
                availIn -= mark;
                nextIn += mark;
            }
            mark = 0;
            bits = 9;
            mask = 511;
            end = 255;
            continue;
        }

        unsigned savedCode = cur;
        if (cur > end) {
            if (cur != end + 1 || prev > end) {
                strm->msg = const_cast<char*>("invalid lzw code");
                return Z_DATA_ERROR;
            }
            m_strBuf[0] = finalChar;
            stackPos = 1;
            cur = prev;
        }

        uint8_t* p = &m_strBuf[stackPos];
        while (cur >= 256) {
            *p++ = m_suffix[cur];
            cur = m_prefix[cur];
        }
        *p = static_cast<uint8_t>(cur);
        unsigned strLen = static_cast<unsigned>(p - m_strBuf.data() + 1);
        finalChar = static_cast<uint8_t>(cur);

        if (end < mask) {
            ++end;
            m_prefix[end] = static_cast<uint16_t>(prev);
            m_suffix[end] = static_cast<uint8_t>(cur);
        }
        prev = savedCode;

        while (strLen > 0x8000u - outIdx) {
            while (outIdx < 0x8000u) {
                m_outBuf[outIdx++] = m_strBuf[--strLen];
            }
            if (WriteChunk(&outState, m_outBuf.data(), outIdx)) {
                strm->next_in = m_outBuf.data();
                return Z_BUF_ERROR;
            }
            outIdx = 0;
        }

        uint8_t* rev = &m_strBuf[strLen];
        do {
            m_outBuf[outIdx++] = *--rev;
        } while (rev > m_strBuf.data());
        stackPos = 0;
    }

    if (outIdx > 0 && WriteChunk(&outState, m_outBuf.data(), outIdx)) {
        strm->next_in = m_outBuf.data();
        return Z_BUF_ERROR;
    }
    return Z_OK;
}

int GunzipJob::Lunpipe(z_stream* strm, int inFd, int outFd) {
    InputState inState{ this, inFd, m_inBuf.data() };
    OutputState outState{ outFd, 1, 0, 0 };

    const uint8_t* nextIn = nullptr;
    unsigned availIn = 0;
    bool firstMember = true;
    strm->next_in = nullptr;

    do {
        if (m_cancelFlag && m_cancelFlag->load()) {
            return kGunzipCanceledCode;
        }

        int b = NextByte(availIn, nextIn, &inState);
        if (b == -1) {
            return (m_cancelFlag && m_cancelFlag->load()) ? kGunzipCanceledCode
                                                          : (firstMember ? Z_DATA_ERROR : Z_OK);
        }

        int b2 = NextByte(availIn, nextIn, &inState);
        if (b != 31 || (b2 != 139 && b2 != 157)) {
            strm->msg = const_cast<char*>("incorrect header check");
            return firstMember ? Z_DATA_ERROR : Z_STREAM_END;
        }
        firstMember = false;

        if (b2 == 157) {
            return UnLzw(availIn, nextIn, &inState, outFd, strm);
        }

        int method = NextByte(availIn, nextIn, &inState);
        if (method != Z_DEFLATED) {
            if (method != -1) {
                strm->msg = const_cast<char*>("unknown compression method");
                return Z_DATA_ERROR;
            }
            return Z_BUF_ERROR;
        }

        int flags = NextByte(availIn, nextIn, &inState);
        int last = 0;
        for (int k = 0; k < 6; ++k) {
            last = NextByte(availIn, nextIn, &inState);
        }
        if (last == -1) {
            return Z_BUF_ERROR;
        }
        if ((flags & 0xE0) != 0) {
            strm->msg = const_cast<char*>("unknown header flags set");
            return Z_DATA_ERROR;
        }

        if ((flags & 4) != 0) {
            int lo = NextByte(availIn, nextIn, &inState);
            int hi = NextByte(availIn, nextIn, &inState);
            if (hi == -1) {
                return Z_BUF_ERROR;
            }
            unsigned extraLen = static_cast<unsigned>(lo) + (static_cast<unsigned>(hi) << 8);
            while (extraLen > availIn) {
                extraLen -= availIn;
                availIn = 0;
                int skip = NextByte(availIn, nextIn, &inState);
                if (skip == -1) {
                    return Z_BUF_ERROR;
                }
                --extraLen;
            }
            availIn -= extraLen;
            nextIn += extraLen;
        }

        if ((flags & 8) != 0) {
            do {
                last = NextByte(availIn, nextIn, &inState);
            } while (last != 0 && last != -1);
        }

        if ((flags & 16) != 0) {
            do {
                last = NextByte(availIn, nextIn, &inState);
            } while (last != 0 && last != -1);
        }

        if ((flags & 2) != 0) {
            NextByte(availIn, nextIn, &inState);
            last = NextByte(availIn, nextIn, &inState);
        }

        if (last == -1) {
            return Z_BUF_ERROR;
        }

        outState.fd = outFd;
        outState.doCrc = 1;
        outState.crc = crc32(0L, Z_NULL, 0);
        outState.totalOut = 0;

        strm->next_in = const_cast<Bytef*>(nextIn);
        strm->avail_in = availIn;

        int ret = inflateBack(
            strm,
            &GunzipJob::ReadChunk, &inState,
            &GunzipJob::WriteChunk, &outState);
        if (ret != Z_STREAM_END) {
            return (m_cancelFlag && m_cancelFlag->load()) ? kGunzipCanceledCode : ret;
        }

        nextIn = strm->next_in;
        availIn = strm->avail_in;
        strm->next_in = nullptr;

        uint32_t expectedCrc = outState.crc;
        for (int shift = 0; shift < 32; shift += 8) {
            int cb = NextByte(availIn, nextIn, &inState);
            if (cb == -1) {
                return Z_BUF_ERROR;
            }
            if (static_cast<uint8_t>(cb) != static_cast<uint8_t>((expectedCrc >> shift) & 0xFFu)) {
                strm->msg = const_cast<char*>("incorrect data check");
                return Z_DATA_ERROR;
            }
        }

        uint32_t expectedLen = outState.totalOut;
        for (int shift = 0; shift < 32; shift += 8) {
            int lb = NextByte(availIn, nextIn, &inState);
            if (lb == -1) {
                return Z_BUF_ERROR;
            }
            if (static_cast<uint8_t>(lb) != static_cast<uint8_t>((expectedLen >> shift) & 0xFFu)) {
                strm->msg = const_cast<char*>("incorrect length check");
                return Z_DATA_ERROR;
            }
        }
    } while (true);
}

bool GunzipJob::Decompress(
    const std::filesystem::path& inPath,
    const std::filesystem::path& outPath,
    const ProgressCallback& onProgress,
    std::atomic<bool>* cancelFlag,
    bool deleteInputOnSuccess) {
    m_onProgress = onProgress;
    m_cancelFlag = cancelFlag;

    m_strBuf.assign(65216, 0);
    m_suffix.assign(65536, 0);
    m_prefix.assign(65536, 0);
    m_outBuf.assign(32768, 0);
    m_inBuf.assign(32768, 0);
    m_window.assign(32768, 0);

    int inFd = _wopen(inPath.c_str(), _O_RDONLY | _O_BINARY, 0);
    if (inFd == -1) {
        return false;
    }

    int outFd = _wopen(outPath.c_str(), _O_WRONLY | _O_CREAT | _O_TRUNC | _O_BINARY, _S_IREAD | _S_IWRITE);
    if (outFd == -1) {
        _close(inFd);
        return false;
    }

    struct _stat64 st{};
    if (_wstat64(inPath.c_str(), &st) < 0) {
        _close(inFd);
        _close(outFd);
        _wunlink(outPath.c_str());
        return false;
    }

    ResetProgress();
    m_fileSize = static_cast<uint64_t>(st.st_size);

    z_stream strm{};
    if (inflateBackInit(&strm, 15, m_window.data()) != Z_OK) {
        _close(inFd);
        _close(outFd);
        _wunlink(outPath.c_str());
        return false;
    }

    int ret = Lunpipe(&strm, inFd, outFd);
    inflateBackEnd(&strm);

    _close(outFd);
    _close(inFd);

    if (ret == Z_OK || ret == Z_STREAM_END) {
        if (m_onProgress) {
            m_onProgress(100);
        }
        if (deleteInputOnSuccess) {
            _wunlink(inPath.c_str());
        }
        return true;
    }

    _wunlink(outPath.c_str());
    return false;
}

} // namespace odin
