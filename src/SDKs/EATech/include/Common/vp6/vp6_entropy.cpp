// On2 VP6 decoder: DC node contexts, motion-vector probabilities and macroblock mode trees.

#include "SDKs/EATech/include/Common/vp6/vp6_decoder.h"

#include <cstring>

extern "C"
{

// DC node probabilities for each neighbour context, a linear function of the frame's DC
// probabilities clamped to 1..255.
void VP6_ConfigureContexts(PB_INSTANCE* pbi)
{
    ClearSysState();

    for (unsigned int luPlane = 0; luPlane < 2; ++luPlane)
    {
        for (unsigned int luContext = 0; luContext < 3; ++luContext)
        {
            for (unsigned int luNode = 0; luNode < 5; ++luNode)
            {
                int liProb = ((pbi->DcProbs[luPlane][luNode] * VP6_DcNodeEqs[luNode][luContext][0] + 128) >> 8) +
                             VP6_DcNodeEqs[luNode][luContext][1];
                if (liProb > 255)
                    liProb = 255;
                if (liProb < 1)
                    liProb = 1;
                pbi->DcNodeContexts[luPlane][luContext][luNode] = static_cast<unsigned char>(liProb);
            }
        }
    }
}

// Read the frame's motion-vector probability updates (a zero update becomes 1).
void VP6_ConfigureMvEntropyDecoder(PB_INSTANCE* pbi, unsigned char /*FrameType*/)
{
    for (int liComponent = 0; liComponent < 2; ++liComponent)
    {
        if (VP6_DecodeBool(&pbi->br, VP6_MvUpdateProbs[liComponent][0]))
        {
            unsigned int luValue = 0;
            for (int liBit = 6; liBit >= 0; --liBit)
                luValue |= VP6_DecodeBool128(&pbi->br) << liBit;
            pbi->IsMvShortProb[liComponent] = static_cast<unsigned char>(luValue << 1);
            if (!pbi->IsMvShortProb[liComponent])
                pbi->IsMvShortProb[liComponent] = 1;
        }

        if (VP6_DecodeBool(&pbi->br, VP6_MvUpdateProbs[liComponent][1]))
        {
            unsigned int luValue = 0;
            for (int liBit = 6; liBit >= 0; --liBit)
                luValue |= VP6_DecodeBool128(&pbi->br) << liBit;
            pbi->MvSignProbs[liComponent] = static_cast<unsigned char>(luValue << 1);
            if (!pbi->MvSignProbs[liComponent])
                pbi->MvSignProbs[liComponent] = 1;
        }
    }

    for (int liComponent = 0; liComponent < 2; ++liComponent)
    {
        unsigned int luNode = 0;
        const unsigned char* UpdateProbs = &VP6_MvUpdateProbs[liComponent][2];
        for (; luNode < 7; ++luNode)
        {
            if (VP6_DecodeBool(&pbi->br, *UpdateProbs++))
            {
                unsigned int luValue = 0;
                for (int liBit = 6; liBit >= 0; --liBit)
                    luValue |= VP6_DecodeBool128(&pbi->br) << liBit;
                pbi->MvShortProbs[liComponent][luNode] = static_cast<unsigned char>(luValue << 1);
                if (!pbi->MvShortProbs[liComponent][luNode])
                    pbi->MvShortProbs[liComponent][luNode] = 1;
            }
        }
    }

    for (int liComponent = 0; liComponent < 2; ++liComponent)
    {
        unsigned int luBit = 0;
        const unsigned char* UpdateProbs = &VP6_MvUpdateProbs[liComponent][9];
        for (; luBit < 8; ++luBit)
        {
            if (VP6_DecodeBool(&pbi->br, *UpdateProbs++))
            {
                unsigned int luValue = 0;
                for (int liBit = 6; liBit >= 0; --liBit)
                    luValue |= VP6_DecodeBool128(&pbi->br) << liBit;
                pbi->MvSizeProbs[liComponent][luBit] = static_cast<unsigned char>(luValue << 1);
                if (!pbi->MvSizeProbs[liComponent][luBit])
                    pbi->MvSizeProbs[liComponent][luBit] = 1;
            }
        }
    }
}

// For every context and previous mode: the probability of repeating the previous mode, and the
// node probabilities of the tree over the other nine modes.
void VP6_BuildModeTree(PB_INSTANCE* pbi)
{
    int i;
    int j;
    int k;

    for (i = 0; i < 10; i++)
    {
        unsigned int Counts[10];

        for (k = 0; k < 3; k++)
        {
            unsigned int Total = 0;

            for (j = 0; j < 10; j++)
            {
                if (i == j)
                    Counts[j] = 0;
                else
                    Counts[j] = 100 * pbi->ModeProbs[k][0][j];
                Total += Counts[j];
            }

            pbi->ProbModeSame[k][i] = static_cast<unsigned char>(
                255 - 255 * pbi->ModeProbs[k][1][i] / (1 + pbi->ModeProbs[k][1][i] + pbi->ModeProbs[k][0][i]));

            Total++;

            // No vector, decoded, nearest or near vector against the rest, then on down the tree.
            pbi->ProbMode[k][i][0] = static_cast<unsigned char>(1 + 255 *
                (Counts[0] + Counts[2] + Counts[3] + Counts[4]) / Total);
            pbi->ProbMode[k][i][1] = static_cast<unsigned char>(1 + 255 *
                (Counts[0] + Counts[2]) / (1 + Counts[0] + Counts[2] + Counts[3] + Counts[4]));
            pbi->ProbMode[k][i][2] = static_cast<unsigned char>(1 + 255 *
                (Counts[1] + Counts[7]) / (1 + Counts[1] + Counts[7] + Counts[5] + Counts[6] + Counts[8] + Counts[9]));
            pbi->ProbMode[k][i][3] = static_cast<unsigned char>(1 + 255 *
                Counts[0] / (1 + Counts[0] + Counts[2]));
            pbi->ProbMode[k][i][4] = static_cast<unsigned char>(1 + 255 *
                Counts[3] / (1 + Counts[3] + Counts[4]));
            pbi->ProbMode[k][i][5] = static_cast<unsigned char>(1 + 255 *
                Counts[1] / (1 + Counts[1] + Counts[7]));
            pbi->ProbMode[k][i][6] = static_cast<unsigned char>(1 + 255 *
                (Counts[5] + Counts[6]) / (1 + Counts[5] + Counts[6] + Counts[8] + Counts[9]));
            pbi->ProbMode[k][i][7] = static_cast<unsigned char>(1 + 255 *
                Counts[5] / (1 + Counts[5] + Counts[6]));
            pbi->ProbMode[k][i][8] = static_cast<unsigned char>(1 + 255 *
                Counts[8] / (1 + Counts[8] + Counts[9]));
        }
    }
}

// A signed mode-probability delta.
int VP6_decodeModeDiff(PB_INSTANCE* pbi)
{
    if (!VP6_DecodeBool(&pbi->br, 205))
        return 0;

    const int liSign = 1 - 2 * VP6_DecodeBool128(&pbi->br);

    if (!VP6_DecodeBool(&pbi->br, 171))
        return liSign << (3 - VP6_DecodeBool(&pbi->br, 83));

    if (!VP6_DecodeBool(&pbi->br, 199))
    {
        if (VP6_DecodeBool(&pbi->br, 140))
            return liSign * 12;
        if (VP6_DecodeBool(&pbi->br, 125))
            return liSign * 16;
        if (VP6_DecodeBool(&pbi->br, 104))
            return liSign * 20;
        return liSign * 24;
    }

    int liMagnitude = 0;
    for (int liBit = 6; liBit >= 0; --liBit)
        liMagnitude |= VP6_DecodeBool128(&pbi->br) << liBit;
    return (liMagnitude * liSign) * 4;
}

// Read the frame's mode probabilities: optionally a vector-quantised set per context, then optional
// deltas, and rebuild the mode trees.
void VP6_DecodeModeProbs(PB_INSTANCE* pbi)
{
    for (int liContext = 0; liContext < 3; ++liContext)
    {
        if (VP6_DecodeBool(&pbi->br, 174))
        {
            int liSet = 0;
            for (int liBit = 3; liBit >= 0; --liBit)
                liSet |= VP6_DecodeBool128(&pbi->br) << liBit;

            for (int liMode = 0; liMode < 10; ++liMode)
            {
                pbi->ModeProbs[liContext][1][liMode] = VP6_ModeVq[liContext][liSet][liMode * 2];
                pbi->ModeProbs[liContext][0][liMode] = VP6_ModeVq[liContext][liSet][liMode * 2 + 1];
            }
        }

        if (VP6_DecodeBool(&pbi->br, 254))
        {
            for (int liMode = 0; liMode < 10; ++liMode)
            {
                int liProb = VP6_decodeModeDiff(pbi);
                liProb += pbi->ModeProbs[liContext][1][liMode];
                if (liProb < 0)
                    liProb = 0;
                else if (liProb > 255)
                    liProb = 255;
                pbi->ModeProbs[liContext][1][liMode] = static_cast<unsigned char>(liProb);

                liProb = VP6_decodeModeDiff(pbi);
                liProb += pbi->ModeProbs[liContext][0][liMode];
                if (liProb < 0)
                    liProb = 0;
                else if (liProb > 255)
                    liProb = 255;
                pbi->ModeProbs[liContext][0][liMode] = static_cast<unsigned char>(liProb);
            }
        }
    }

    VP6_BuildModeTree(pbi);
}

}
