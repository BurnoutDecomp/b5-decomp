#pragma once

#include "types.hpp"

// rw::core::filesys::detail::ListSingle<T> -- the intrusive singly-linked list the filesys
// Manager keeps its registered Devices in and each Device keeps its queued AsyncOps in.
// Nodes link forward through their own `mpNext` member (node +0x00). The console carries one
// out-of-line copy of InsertAfter / Remove shared by both instantiations (0x82BBDE70 /
// 0x82BBDED0); Append is inlined into Manager::RegisterDevice.

namespace rw
{
    namespace core
    {
        namespace filesys
        {
            namespace detail
            {
                // DecFIGS list.h:112 and the Xbox 360 SDK map attest Begin and
                // the pointer-valued dereference and increment operators.
                // LegacySrc list.h defines the link lifetime. ARTIST 0x82BBE2DC
                // clears the link after destroying the device's operation list.
                struct ListNodeS
                {
                    ListNodeS() : mpNext(0) {}
                    ~ListNodeS() { mpNext = 0; }
                    ListNodeS* mpNext;
                };

                template <class T>
                struct ListSingleIterator
                {
                    explicit ListSingleIterator(T* lpNode) : mpNode(lpNode) {}

                    T* operator*() const { return mpNode; }
                    T* operator++() { return mpNode = static_cast<T*>(mpNode->mpNext); }

                private:
                    T* mpNode;
                };

                template <class T>
                struct ListSingle
                {
                    T*  mpHead;    // +0x00
                    T*  mpTail;    // +0x04
                    u32 muCount;   // +0x08

                    // DecFIGS list.h declares the empty-list constructor. ARTIST inlines
                    // the three clear stores in Device 0x82BBE1A8 and Manager 0x82BBE434.
                    ListSingle() : mpHead(0), mpTail(0), muCount(0) {}

                    // Unlink the remaining nodes without freeing their storage.
                    ~ListSingle()
                    {
                        T* lpNode = mpHead;
                        T* lpNext = mpHead;
                        while (lpNode && lpNode->mpNext)
                        {
                            lpNext = static_cast<T*>(lpNode->mpNext);
                            lpNode->mpNext = 0;
                            lpNode = lpNext;
                        }
                        mpHead = mpTail = 0;
                        muCount = 0;
                    }

                    // Link lpNode at the tail. The empty-list arm comes first (rwcore
                    // list_inlines.h; ARTIST Manager::RegisterDevice 0x82BBE388 falls
                    // through to `mpHead = lpNode`).
                    void Append(T* lpNode)
                    {
                        T* lpTail = mpTail;
                        lpNode->mpNext = 0;
                        mpTail = lpNode;
                        ++muCount;
                        if (lpTail == 0)
                            mpHead = lpNode;
                        else
                            lpTail->mpNext = lpNode;
                    }

                    // Link lpNode at the head, keeping mpTail current.
                    void Push(T* lpNode)
                    {
                        lpNode->mpNext = mpHead;
                        mpHead = lpNode;
                        ++muCount;
                        if (lpNode->mpNext == 0)
                            mpTail = lpNode;
                    }

                    // Unlink and return the head node (null when empty), clearing its link
                    // (DecFIGS list_inlines.h:51 `T* Pop()`, body as LegacySrc's rwcore
                    // list_inlines.h; no out-of-line copy in ARTIST: inlined into
                    // Device::ThreadEntry 0x82BBF420 and Stream::restartstream 0x82BC0724).
                    T* Pop()
                    {
                        T* lpHeadNode = mpHead;

                        if (mpHead != 0)
                        {
                            if (mpHead == mpTail)
                            {
                                mpHead = 0;
                                mpTail = 0;
                            }
                            else
                            {
                                mpHead = static_cast<T*>(mpHead->mpNext);
                            }

                            --muCount;

                            if (lpHeadNode != 0)
                                lpHeadNode->mpNext = 0;
                        }

                        return lpHeadNode;
                    }

                    // The node luIndex links after the head (DecFIGS list_inlines.h:78, body as
                    // LegacySrc's; inlined into Stream::parsechunks 0x82BBF320..0x82BBF334).
                    T* GetNode(unsigned int luIndex)
                    {
                        T* lpRetNode = mpHead;

                        while (luIndex-- != 0)
                            lpRetNode = static_cast<T*>(lpRetNode->mpNext);

                        return lpRetNode;
                    }

                    // DecFIGS list.h:86.
                    T* GetHead() const
                    {
                        return mpHead;
                    }

                    ListSingleIterator<T> Begin()
                    {
                        return ListSingleIterator<T>(mpHead);
                    }

                    // Insert lpNode after lpAfter (lpAfter == null -> push front), keeping
                    // mpTail current and bumping the count. ARTIST 0x82BBDE70 lays the
                    // push-front arm first, as rwcore list_inlines.h orders it.
                    void InsertAfter(T* lpAfter, T* lpNode)
                    {
                        if (lpAfter == 0)
                        {
                            Push(lpNode);
                        }
                        else
                        {
                            if (lpAfter->mpNext == 0)
                                mpTail = lpNode;
                            lpNode->mpNext = lpAfter->mpNext;
                            lpAfter->mpNext = lpNode;
                            ++muCount;
                        }
                    }

                    // Unlink lpNode. lpPrev is an optional predecessor node to start the
                    // forward scan from (null -> scan from mpHead). True if lpNode was
                    // removed (its link is then cleared). ARTIST 0x82BBDED0 tests the
                    // head case first, as rwcore list_inlines.h orders it.
                    bool Remove(T* lpNode, T* lpPrev)
                    {
                        bool lbRemoved = false;

                        if (lpNode == mpHead)
                        {
                            lbRemoved = true;
                            --muCount;
                            if (lpNode == mpTail)
                            {
                                mpTail = 0;
                                mpHead = 0;
                            }
                            else
                            {
                                mpHead = static_cast<T*>(lpNode->mpNext);
                            }
                        }
                        else if (mpHead != 0)
                        {
                            if (lpPrev == 0)
                                lpPrev = mpHead;

                            while (lpPrev->mpNext != 0 && lpPrev->mpNext != lpNode)
                                lpPrev = static_cast<T*>(lpPrev->mpNext);

                            if (lpPrev->mpNext != 0 && lpPrev->mpNext == lpNode)
                            {
                                lbRemoved = true;
                                --muCount;
                                lpPrev->mpNext = lpNode->mpNext;
                                if (lpNode == mpTail)
                                    mpTail = lpPrev;
                            }
                        }

                        if (lbRemoved)
                            lpNode->mpNext = 0;

                        return lbRemoved;
                    }
                };
            }
        }
    }
}
