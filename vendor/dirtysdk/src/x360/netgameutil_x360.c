// C, as the original (DWARF home core/source/game/netgameutil.c), definitions in its DWARF line
// order (Create :174, Destroy :211, Reset :234, Control :290, Connect :348, Complete :465,
// Status :598): the module's unpooled literals sit in .data in that order (ARTIST 0x82F829D8..).

#include "netgameutil.h"
#include "commall_x360_internal.h"
#include "dirtylib.h"
#include "dirtymem.h"
#include "platform.h"
#include "protoadvt.h"
#include <stddef.h>
#include <string.h>

typedef struct CommUDPRef CommUDPRef;   // DirtySDK is C
struct CommUDPRef;
typedef struct CommSRPRef CommSRPRef;   // DirtySDK is C
struct CommSRPRef;
typedef struct CommTCPRef CommTCPRef;   // DirtySDK is C
struct CommTCPRef;
CommUDPRef* CommUDPConstruct(s32 maxWidth, s32 maxInput, s32 maxOutput);
CommSRPRef* CommSRPConstruct(s32 maxWidth, s32 maxInput, s32 maxOutput);
CommTCPRef* CommTCPConstruct(s32 maxWidth, s32 maxInput, s32 maxOutput);
char* ds_strnzcpy(char* pDest, const char* pSource, s32 size);

typedef struct NetGameUtilRefT NetGameUtilRefT;   // DirtySDK is C
struct NetGameUtilRefT
{

    s32 memgroup;
    char* table;
    char kind[32];
    char addr[128];
    ProtoAdvtRefT* advt;
    ProtoAdvtRefT* find;
    s32 hosting;
    u32 hostip;
    u32 hostport;
    u32 peerip;
    u32 peerport;
    SocketT* pSocket;
    u32 proto;
    s32 maxwid;
    s32 maxout;
    s32 maxinp;
    s32 advtfreq;
    s32 clientid;
    s32 rclientid;
    // DWARF netgameutil.c:104-111: the transport ports are an array of an anonymous struct.
    struct
    {
        CommRef* comm;
        u32 tick;
        u32 wait;
    } port[4];
};

CGS_STATIC_ASSERT(sizeof(NetGameUtilRefT) == 0x114, "ARTIST NetGameUtil allocation");
CGS_STATIC_ASSERT(offsetof(NetGameUtilRefT, advt) == 0xA8, "ARTIST advertisement");
CGS_STATIC_ASSERT(offsetof(NetGameUtilRefT, find) == 0xAC, "ARTIST discovery");
CGS_STATIC_ASSERT(offsetof(NetGameUtilRefT, proto) == 0xC8, "ARTIST protocol selector");
CGS_STATIC_ASSERT(offsetof(NetGameUtilRefT, port) == 0xE4, "ARTIST transport ports");

static const s32 NETGAMEUTIL_MEMID = 0x6e677574;


// ARTIST 0x82B2FCC0
NetGameUtilRefT* NetGameUtilCreate()
{
    const s32 group = DirtyMemGroupQuery();
    NetGameUtilRefT* ref = (NetGameUtilRefT*)(DirtyMemAlloc(sizeof(NetGameUtilRefT), NETGAMEUTIL_MEMID, group));
    if (!ref)
    {
        NetPrintfCode("netgameutil: unable to allocate module state\n");
        return 0;
    }

    memset(ref, 0, sizeof(*ref));
    ref->memgroup = group;
    // The defaults go through the control selects: ARTIST inlines NetGameUtilControl here and
    // prints its own literals (0x82F82A50/9C/BC, behind Control's clid/rcid texts).
    NetGameUtilControl(ref, 0x6d776964, 240); // mwid (stored +12: 252)
    NetGameUtilControl(ref, 0x6d696e70, 32);  // minp
    NetGameUtilControl(ref, 0x6d6f7574, 32);  // mout
    return ref;
}

// ARTIST 0x82B2FD68
void NetGameUtilDestroy(NetGameUtilRefT* ref)
{
    NetGameUtilReset(ref);
    DirtyMemFree(ref, NETGAMEUTIL_MEMID, ref->memgroup);
}

// ARTIST 0x82B2F5A8
void NetGameUtilReset(NetGameUtilRefT* ref)
{
    s32 i;
    for (i = 0; i < 4; ++i)
    {
        CommRef* comm = ref->port[i].comm;
        if (comm)
            comm->Destroy(comm);
        ref->port[i].comm = 0;
    }
    if (ref->find)
    {
        ProtoAdvtDestroy(ref->find);
        ref->find = 0;
    }
    if (ref->advt)
    {
        ProtoAdvtDestroy(ref->advt);
        ref->advt = 0;
    }
    ref->proto = 0;
}

// ARTIST 0x82B2F620
void NetGameUtilControl(NetGameUtilRefT* ref, s32 selector, s32 value)
{
    if (selector == 0x636c6964) // clid
    {
        ref->clientid = value;
        NetPrintfCode("netgameutil: setting clid=0x%08x\n", (u32)value);
    }
    if (selector == 0x72636964) // rcid
    {
        ref->rclientid = value;
        NetPrintfCode("netgameutil: setting rcid=0x%08x\n", (u32)value);
    }
    if (selector == 0x6d776964) // mwid
    {
        if (value <= 1200)
        {
            ref->maxwid = value + 12;
            NetPrintfCode("netgameutil: setting mwid=%d\n", ref->maxwid);
            return;
        }
        NetPrintfCode("netgameutil: mwid value of %d is too large\n", value);
    }
    if (selector == 0x6d696e70) // minp
    {
        ref->maxinp = value;
        NetPrintfCode("netgameutil: setting minp=%d\n", value);
    }
    if (selector == 0x6d6f7574) // mout
    {
        ref->maxout = value;
        NetPrintfCode("netgameutil: setting mout=%d\n", value);
    }
    if (selector == 0x61647666) // advf
    {
        ref->advtfreq = value;
        NetPrintfCode("netgameutil: setting advf=%d\n", value);
    }
}

// ARTIST 0x82B2F720
s32 NetGameUtilConnect(NetGameUtilRefT* ref, s32 connection, const char* address)
{
    const s32 mode = connection & 3;
    s32 i;
    s32 result;
    if (mode == 0 || (connection & 0x700) == 0)
    {
        NetPrintfCode("netgameutil: invalid conn param\n");
        return -1;
    }

    strcpy(ref->addr, address);
    ref->hosting = ((u32)connection >> 1) & 1;
    ref->proto = connection & ~3u;
    NetPrintfCode("netgameutil: connect %d %s\n", connection, address);

    for (i = 0; i < 4; ++i)
    {
        if (ref->port[i].comm)
            ref->port[i].comm->Destroy(ref->port[i].comm);
        ref->port[i].comm = 0;
        ref->port[i].tick = 0;
    }

    if (mode == 3)
    {
        if (!ref->find)
        {
            ProtoAdvtRefT* find;
            DirtyMemGroupEnter(ref->memgroup);
            find = ProtoAdvtConstruct(8);
            DirtyMemGroupLeave();
            ref->find = find;
        }
        // ARTIST's 0x8324EBD8 note is empty and only read by this call.
        ProtoAdvtAnnounce(ref->find, "GmUtil", address, "", "TCP:~1:1024\tUDP:~1:1024", 0);
        return 0;
    }

    DirtyMemGroupEnter(ref->memgroup);
    if (connection & 0x100)
    {
        ref->port[0].comm = (CommRef*)(CommUDPConstruct(ref->maxwid, ref->maxinp, ref->maxout));
        ref->port[0].wait = 0;
    }
    else if (connection & 0x400)
    {
        ref->port[1].comm = (CommRef*)(CommSRPConstruct(ref->maxwid, ref->maxinp, ref->maxout));
        ref->port[1].wait = 0;
    }
    else if (connection & 0x200)
    {
        ref->port[2].comm = (CommRef*)(CommTCPConstruct(ref->maxwid, ref->maxinp, ref->maxout));
        ref->port[2].wait = (ref->port[0].comm || ref->port[1].comm) ? 5000 : 0;
    }

    // ARTIST 82B2F8BC through 82B2F8DC enters transport dispatch at the
    // first populated slot. Exhausting the scan goes to the group exit.
    i = 0;
    result = 0;
    do
    {
        if (ref->port[i].comm)
            goto selected;
    } while (++i < 4);
    goto leave;
selected:
    if (ref->port[i].comm->Control)
    {
        ref->port[i].comm->Control(ref->port[i].comm, 0x636c6964, ref->clientid, 0); // clid
        ref->port[i].comm->Control(ref->port[i].comm, 0x72636964, ref->rclientid, 0); // rcid
    }
    if (connection & 2)
        result = ref->port[i].comm->Connect(ref->port[i].comm, address);
    else if (connection & 1)
        result = ref->port[i].comm->Listen(ref->port[i].comm, address);
    ref->pSocket = ref->port[i].comm->sockptr;
leave:
    DirtyMemGroupLeave();
    return result;
}

// ARTIST 0x82B2F9A0; DWARF netgameutil.c:465 (i :466, conn :467, tick :468; text :479, peer / host :480).
void* NetGameUtilComplete(NetGameUtilRefT* ref)
{
    s32 i;
    s32 conn = -1;
    u32 tick = 0;

    // see if we have a discovery in progress and no transport yet
    if (ref->find != 0)
    {
        for (i = 0; (i < 4) && (ref->port[i].comm == 0); ++i)
            ;
        if (i == sizeof(ref->port) / sizeof(ref->port[0]))
        {
            char text[256];
            u32 peer, host;
            peer = ProtoAdvtLocate(ref->find, "GmUtil", ref->addr, &host, 0);
            if (peer != 0)
            {
                NetPrintfCode("netgameutil: located peer=%08x, host=%08x\n", peer, host);
                if (peer > host)
                {
                    ref->hostip = peer;
                    ref->peerip = host;
                    ds_snzprintf(text, sizeof(text), "%d.%d.%d.%d%s",
                                 (u8)(peer >> 24), (u8)(peer >> 16), (u8)(peer >> 8), (u8)peer, ref->addr);
                    NetGameUtilConnect(ref, ref->proto | 2, text);
                }
                else
                {
                    ref->hostip = host;
                    ref->peerip = peer;
                    ds_strnzcpy(text, ref->addr, sizeof(text));
                    NetGameUtilConnect(ref, ref->proto | 1, text);
                }
            }
        }
    }

    for (i = 0; i < 4; ++i)
    {
        if (ref->port[i].comm != 0)
        {
            if (tick == 0)
                tick = ref->port[i].comm->Tick(ref->port[i].comm);
            if (ref->port[i].comm->Status(ref->port[i].comm) == 3)
            {
                if (ref->port[i].tick == 0)
                    ref->port[i].tick = tick;
                if (tick >= ref->port[i].tick + ref->port[i].wait)
                {
                    conn = i;
                    ref->hostip = ref->port[i].comm->hostip;
                    ref->hostport = ref->port[i].comm->hostport;
                    ref->peerip = ref->port[i].comm->peerip;
                    ref->peerport = ref->port[i].comm->peerport;
                    NetPrintfCode("netgameutil: connection complete\n");
                    break;
                }
            }
        }
    }

    if (conn >= 0)
    {
        for (i = 0; i < 4; ++i)
        {
            if ((i != conn) && (ref->port[i].comm != 0))
            {
                ref->port[i].comm->Destroy(ref->port[i].comm);
                ref->port[i].comm = 0;
            }
        }
        if (ref->advt != 0)
        {
            ProtoAdvtDestroy(ref->advt);
            ref->advt = 0;
        }
        if (ref->find != 0)
        {
            ProtoAdvtDestroy(ref->find);
            ref->find = 0;
        }
    }
    return (conn >= 0) ? ref->port[conn].comm : 0;
}

// ARTIST 0x82B2FBD8; PS3 lines 600..629: the selectors one after the other.
s32 NetGameUtilStatus(NetGameUtilRefT* ref, s32 iSelect, void* pBuf, s32 iBufSize)
{
    if (iSelect == 0x686f7374) return ref->hosting == 0;   // host
    if (iSelect == 0x6a6f696e) return ref->hosting == 1;   // join
    if (iSelect == 0x686f6970) return (s32)ref->hostip;    // hoip
    if (iSelect == 0x68707274) return (s32)ref->hostport;  // hprt
    if (iSelect == 0x70656970) return (s32)ref->peerip;    // peip
    if (iSelect == 0x70707274) return (s32)ref->peerport;  // pprt
    if ((iSelect == 0x736f636b) && (iBufSize == (s32)sizeof(ref->pSocket))) // sock
    {
        memcpy(pBuf, &ref->pSocket, sizeof(ref->pSocket));
        return sizeof(ref->pSocket);
    }
    return -1;
}
