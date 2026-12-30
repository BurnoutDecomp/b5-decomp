// On2 VP6 decoder: Huffman trees for the Huffman-coded coefficient partition, derived from the
// arithmetic coder's token probabilities.

#include "SDKs/EATech/include/Common/vp6/vp6_decoder.h"

namespace
{
    const int KI_DCT_EOB_TOKEN = 11;
    const int KI_ZERO_TOKEN = 0;

    // Entry of the frequency-sorted list the tree is built from.
    struct SORT_NODE
    {
        int        Next;    // index of the next (more frequent) entry, -1 at the end
        int        Freq;
        HUFF_CHILD Value;   // the token, or the tree node this entry stands for
    };
}

extern "C"
{

// Build a Huffman tree over Values tokens from their frequencies (a zero frequency counts as 1).
// Internal nodes are filled from HuffTreeRoot[Values - 2] down to the root at HuffTreeRoot[0].
void VP6_BuildHuffTree(HUFF_NODE* HuffTreeRoot, unsigned int* Counts, int Values)
{
    SORT_NODE List[64];
    int Head = 0;
    int NextNode = Values - 1;
    int Free;
    int i;

    for (i = 0; i < Values; i++)
    {
        List[i].Value.Value = i;
        List[i].Value.Leaf = 1;
        if (Counts[i] == 0)
            Counts[i] = 1;
        List[i].Freq = Counts[i];
        List[i].Next = -1;
    }

    Free = Values;

    // Sort the leaves into a list of ascending frequency.
    for (i = 1; i < Values; i++)
    {
        int Current = Head;
        int Previous = Head;

        while (Current != -1 && List[i].Freq > List[Current].Freq)
        {
            Previous = Current;
            Current = List[Current].Next;
        }

        if (Current == Head)
        {
            Head = i;
            List[i].Next = Current;
        }
        else
        {
            List[Previous].Next = i;
            List[i].Next = Current;
        }
    }

    // Repeatedly join the two least frequent entries under a new node.
    while (List[Head].Next != -1)
    {
        const int First = Head;
        const int Second = List[Head].Next;
        const int Sum = List[First].Freq + List[Second].Freq;

        --NextNode;
        HuffTreeRoot[NextNode].Left = List[First].Value;
        HuffTreeRoot[NextNode].Right = List[Second].Value;
        HuffTreeRoot[NextNode].Freq = static_cast<unsigned char>(256 * List[First].Freq / Sum);

        List[Free].Value.Leaf = 0;
        List[Free].Value.Value = NextNode;
        List[Free].Freq = Sum;
        List[Free].Next = -1;

        Head = List[Second].Next;

        int Current = Head;
        int Previous = Head;

        while (Current != -1 && Sum > List[Current].Freq)
        {
            Previous = Current;
            Current = List[Current].Next;
        }

        if (Current == Head)
        {
            Head = Free;
            List[Free].Next = Current;
        }
        else
        {
            List[Previous].Next = Free;
            List[Free].Next = Current;
        }
        Free++;
    }
}

// Where a walk of up to six bits from the root ends, for every six-bit pattern.
void VP6_BuildHuffLookupTable(const HUFF_NODE* HuffTreeRoot, unsigned short* HuffTable)
{
    for (int i = 0; i < 64; i++)
    {
        HUFF_CHILD Node;
        int Length = 0;
        Node.Value = 0;
        Node.Leaf = 0;
        int Bit = 6;

        do
        {
            Bit--;
            Length++;
            if ((i >> Bit) & 1)
                Node = HuffTreeRoot[Node.Value].Right;
            else
                Node = HuffTreeRoot[Node.Value].Left;
        } while (!Node.Leaf && Bit > 0);

        HuffTable[i] = static_cast<unsigned short>((((Length << 11) | Node.Value) << 1) | Node.Leaf);
    }
}

// Fully decode every eight-bit pattern that holds a whole DC token (with its extra bits and sign,
// or its zero-run length).
void VP6_BuildDCUnpackLookupTable(const HUFF_NODE* HuffTreeRoot, _DcUnpackLut* DcTable)
{
    for (int i = 0; i < 256; i++)
    {
        HUFF_CHILD Node;
        int Used = 0;
        int Bit;

        DcTable[i].Coeff = 0;
        DcTable[i].DctEobToken = 0;
        DcTable[i].CurrentDcRunLen = 0;
        DcTable[i].Prec = 0;
        DcTable[i].NumBitsToConsume = 0;

        Node.Value = 0;
        Node.Leaf = 0;
        Bit = 8;

        do
        {
            Bit--;
            Used++;
            if ((i >> Bit) & 1)
                Node = HuffTreeRoot[Node.Value].Right;
            else
                Node = HuffTreeRoot[Node.Value].Left;
        } while (!Node.Leaf && Bit > 0);

        if (Node.Leaf)
        {
            const int Token = Node.Value;

            if (Token == KI_DCT_EOB_TOKEN)
            {
                DcTable[i].NumBitsToConsume = Used;
                DcTable[i].DctEobToken = 1;
            }
            else if (Token == KI_ZERO_TOKEN)
            {
                unsigned int Run;

                if (8 - Used < 2)
                    continue;
                Used += 2;
                Run = 1 + ((i >> (8 - Used)) & 3);

                if (Run == 3)
                {
                    if (8 - Used < 2)
                        continue;
                    Used += 2;
                    Run = 3 + ((i >> (8 - Used)) & 3);
                }
                else if (Run == 4)
                {
                    if (8 - Used < 3)
                        continue;
                    Used += 1;
                    if ((i >> (8 - Used)) & 1)
                    {
                        if (8 - Used < 6)
                            continue;
                        Used += 6;
                        Run = 11 + ((i >> (8 - Used)) & 0x3F);
                    }
                    else
                    {
                        Used += 2;
                        Run = 7 + ((i >> (8 - Used)) & 3);
                    }
                }

                DcTable[i].CurrentDcRunLen = Run - 1;
                DcTable[i].NumBitsToConsume = Used;
                DcTable[i].Prec = 0;
            }
            else
            {
                int Value = VP6_DctRangeMinVals[Token];
                int Sign;

                if (Token > 4)
                {
                    if (Token <= 9)
                    {
                        if (8 - Used < Token - 4)
                            continue;
                        Used += Token - 4;
                        Value += (i >> (8 - Used)) & ((1 << (Token - 4)) - 1);
                    }
                    else
                    {
                        if (8 - Used < 11)
                            continue;
                        Used += 11;
                        Value += (i >> (8 - Used)) & 0x7FF;
                    }
                }

                if (8 - Used < 1)
                    continue;
                Used += 1;
                Sign = (i >> (8 - Used)) & 1;
                DcTable[i].Coeff = static_cast<short>((Value ^ -Sign) + Sign);
                DcTable[i].Prec = (Value > 1) ? 2 : 1;
                DcTable[i].NumBitsToConsume = Used;
            }
        }
        else
        {
            DcTable[i].Coeff = 0;
            DcTable[i].DctEobToken = 0;
            DcTable[i].CurrentDcRunLen = 0;
            DcTable[i].Prec = 0;
            DcTable[i].NumBitsToConsume = 0;
        }
    }
}

// Code word and length of every token, by walking the tree.
void VP6_CreateCodeArray(const HUFF_NODE* HuffRoot, int HuffTreeIndex, unsigned int* HuffCodeArray,
                         unsigned char* HuffCodeLengthArray, unsigned int CodeValue, int CodeLength)
{
    // The right branch continues in this call (ARTIST 0x82B5FFF8).
    if (HuffRoot[HuffTreeIndex].Left.Leaf)
    {
        HuffCodeArray[HuffRoot[HuffTreeIndex].Left.Value] = (CodeValue << 1) + 0;
        HuffCodeLengthArray[HuffRoot[HuffTreeIndex].Left.Value] = static_cast<unsigned char>(CodeLength + 1);
    }
    else
    {
        VP6_CreateCodeArray(HuffRoot, HuffRoot[HuffTreeIndex].Left.Value, HuffCodeArray, HuffCodeLengthArray,
                            (CodeValue << 1) + 0, CodeLength + 1);
    }

    if (HuffRoot[HuffTreeIndex].Right.Leaf)
    {
        HuffCodeArray[HuffRoot[HuffTreeIndex].Right.Value] = (CodeValue << 1) + 1;
        HuffCodeLengthArray[HuffRoot[HuffTreeIndex].Right.Value] = static_cast<unsigned char>(CodeLength + 1);
    }
    else
    {
        VP6_CreateCodeArray(HuffRoot, HuffRoot[HuffTreeIndex].Right.Value, HuffCodeArray, HuffCodeLengthArray,
                            (CodeValue << 1) + 1, CodeLength + 1);
    }
}

}
