#include "SDKs/EATech/rwmovie/videorenderable.h"

// Reconstructed from BURNOUT_X360_ARTIST.XEX
//   rw::movie::VideoRenderable::GetDataBufSizes  @ 0x82BC0F18
//   rw::movie::VideoRenderable::VideoRenderable  @ 0x82BC0EB8
//   rw::movie::VideoRenderable::~VideoRenderable @ 0x82B42DC0
//
// GetDataBufSizes computes the three plane sizes for a frame of width*height pixels,
// per pixel format (a3) and a planar/packed flag (a4). The constructor zero-inits the
// renderable and installs the magic word (0x37047734) and invalid-format value (4);
// the destructor clears the magic word.

namespace rw
{
    namespace movie
    {
        void VideoRenderable::GetDataBufSizes(unsigned int liWidth, unsigned int liHeight, VideoFormat luFormat, unsigned int liPacked, u32* pOutSizes)
        {
            switch (luFormat)
            {
            case VIDEOFORMAT_YV12:
            case VIDEOFORMAT_YV12_BORDER48:
                if (liPacked == 1)
                {
                    pOutSizes[0] = ((liWidth * liHeight) / 2) * 3;
                    pOutSizes[1] = 0;
                    pOutSizes[2] = 0;
                }
                else
                {
                    pOutSizes[0] = liWidth * liHeight;
                    pOutSizes[1] = (liWidth * liHeight) / 4;
                    pOutSizes[2] = (liWidth * liHeight) / 4;
                }
                break;

            case VIDEOFORMAT_RGB24:
                if (liPacked == 1)
                {
                    pOutSizes[0] = liWidth * liHeight * 3;
                    pOutSizes[1] = 0;
                    pOutSizes[2] = 0;
                }
                break;

            case VIDEOFORMAT_ARGB32:
                if (liPacked == 1)
                {
                    pOutSizes[0] = liWidth * liHeight * 4;
                    pOutSizes[1] = 0;
                    pOutSizes[2] = 0;
                }
                break;
            }
        }

        VideoRenderable::VideoRenderable()
        {
            mData[0] = 0;
            mData[1] = 0;
            mData[2] = 0;
            mSize[0] = 0;
            mSize[1] = 0;
            mSize[2] = 0;
            // ARTIST leaves the three stride words untouched.
            mWidth = 0;
            mHeight = 0;
            mFormat = VIDEOFORMAT_MAXNUM;
            mFrameNumber = 0;
            mNumBuffersUsed = 0;
            mUseCount = 0;
            mContext[0] = 0;
            mContext[1] = 0;
            mContext[2] = 0;
            // ARTIST stores the magic word and the ready flag behind the contexts (0x82BC0F04, 0x82BC0F08).
            mMagicNumber = KU_MAGIC_NUMBER;
            mIsReadyToRender = false;
            mDropFrameFlag = false;
            mFlipFlag = false;
        }

        VideoRenderable::~VideoRenderable()
        {
            mMagicNumber = 0;
        }
    }
}
