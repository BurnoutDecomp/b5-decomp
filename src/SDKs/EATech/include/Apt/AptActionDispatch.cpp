// ===========================================================================
// EATech Apt -- AptActionInterpreter::sGlobalTable, the ActionScript opcode ->
// handler dispatch table that runStream indexes by bytecode byte.
//
// The opcode->handler MAP was EXTRACTED from the X360 ARTIST decrypted XEX: the
// static table lives at vaddr 0x82F73068 (the dispatch in runStream @0x82ADD440
// does `r28 = &off_82F73068; r11 = table[opcode]; bctrl`). Read from
// IDA Files/BURNOUT_X360_ARTIST_Decrypted_Uncompressed.xex at
//   file_off = 0x3000 + (vaddr - 0x82000000)
// as big-endian 4-byte function pointers, then each entry resolved to its handler
// via the named X360 exports. Valid range: opcodes 0x00..0xB8 (data past 0xB8 is
// the following StringPool constants, not table entries). 0x82AD5078 = the engine's
// shared no-op STUB (used for genuinely-unhandled opcodes).
//
// FULL EXTRACTED MAP (opcode = handler; (*) = handler reconstructed + wired below,
// the rest are the no-op stub until built):
//   0x00 Return            0x04 NextFrame         0x05 PrevFrame
//   0x06 Play              0x07 Stop              0x08/09 STUB
//   0x0A Add(*)            0x0B Subtract(*)       0x0C Multiply(*)
//   0x0D Divide(*)         0x0E Equals(*)         0x0F LessThan(*)
//   0x10 And(*)            0x11 Or(*)             0x12 Not(*)
//   0x13 StringEquals      0x14 StringLength      0x15 SubString
//   0x17 Pop(*)            0x18 ToInteger(*)      0x1C GetVariable
//   0x1D SetVariable       0x20 SetTarget2        0x21 StringAdd
//   0x22 GetProperty       0x23 SetProperty       0x24 CloneSprite
//   0x25 RemoveSprite      0x26 Trace             0x27 StartDragMovie
//   0x28 StopDragMovie     0x2A Throw             0x2B CastOp
//   0x2C ImplementsOp      0x30 Random            0x33 AsciiToChar
//   0x34 GetTimer          0x3A Delete            0x3B Delete2
//   0x3C DefineLocal       0x3D CallFunction      0x3E Return
//   0x3F Modulo(*)         0x40 NewObject         0x41 DefineLocal2
//   0x42 InitArray         0x43 InitObject        0x44 TypeOf
//   0x45 TargetPath        0x46 Enumerate         0x47 Add2
//   0x48 LessThan2         0x49 Equals2           0x4A ToNumber
//   0x4B ToString          0x4C PushDuplicate(*)  0x4D StackSwap(*)
//   0x4E GetMember         0x4F SetMember         0x50 Increment(*)
//   0x51 Decrement(*)      0x52 CallMethod        0x53 NewMethod
//   0x55 Enumerate         0x56 PushThis          0x58 PushGlobal
//   0x59 Push0(*)          0x5A Push1             0x5B CallFuncAndPop
//   0x5C CallFuncSetVar    0x5D CallMethodPop     0x5E CallMethodSetVar
//   0x60 BitAnd(*)         0x61 BitOr(*)          0x62 BitXor(*)
//   0x63 BitLShift(*)      0x64 BitRShift(*)      0x67 Greater(*)
//   0x69 Extends           0x70 PushThisVariable  0x71 PushGlobalVariable
//   0x72 PushZeroSetVar    0x73 PushTrue(*)       0x74 PushFalse(*)
//   0x75 PushUndefined(*)  0x76 PushNULL(*)       0x77 TraceStart
//   0x81 GotoFrame         0x83 GetUrl            0x87 StoreRegister
//   0x88 DefineDictionary  0x8B SetTarget         0x8C GotoLabel
//   0x8E DefineFunction2   0x8F Try               0x96 Push
//   0x99 BranchAlways(*)   0x9A GetUrl2           0x9B DefineFunction
//   0x9D BranchIfTrue(*)   0x9E CallFrame         0x9F GotoFrame2
//   0xA1 PushString (@0x82AF4128)
//   0xA2 PushStringDictByte 0xA3 PushStringDictWord
//   0xA4 PushStringGetVar  0xA5 PushStringGetMember
//   0xA6 PushStringSetVar  0xA7 PushStringSetMember
//   0xAE StringDictByteGetVar  0xAF StringDictByteGetMember
//   0xB0 DictCallFuncPop   0xB1 DictCallFuncSetVar 0xB2 DictCallMethodPop
//   0xB3 DictCallMethodSetVar  0xB4 PushFloat     0xB5 PushByte
//   0xB6 PushWord          0xB7 PushDWord         0xB8 BranchIfFalse(*)
// (0x94 With, 0x9C..., and a few others map to handlers not yet placed.)
//
// EA SDK identifiers kept verbatim (CXX_NAMING_CONVENTIONS external-API exception).
// ===========================================================================

#include "SDKs/EATech/include/Apt/AptActionInterpreter.h"

// The shared handler installed at every unhandled/unused opcode slot -- the engine's own
// empty dispatch routine at X360 0x82AD5078 (leaves the operand stack untouched). The real
// engine ships this as a genuine do-nothing handler, so the empty body is faithful.
void AptActionInterpreter::_FunctionAptActionStub(AptActionInterpreter*, LocalContextT*)
{
}

// The opcode table, initialised data on the console: a handler at its opcode, the empty one everywhere else.
AptActionInterpreter::AptActionHandler AptActionInterpreter::sGlobalTable[256] =
{
    &_FunctionAptActionReturn,                      // 0x00
    &_FunctionAptActionStub,                        // 0x01
    &_FunctionAptActionStub,                        // 0x02
    &_FunctionAptActionStub,                        // 0x03
    &_FunctionAptActionNextFrame,                   // 0x04
    &_FunctionAptActionPrevFrame,                   // 0x05
    &_FunctionAptActionPlay,                        // 0x06
    &_FunctionAptActionStop,                        // 0x07
    &_FunctionAptActionStub,                        // 0x08
    &_FunctionAptActionStub,                        // 0x09
    &_FunctionAptActionAdd,                         // 0x0A
    &_FunctionAptActionSubtract,                    // 0x0B
    &_FunctionAptActionMultiply,                    // 0x0C
    &_FunctionAptActionDivide,                      // 0x0D
    &_FunctionAptActionEquals,                      // 0x0E
    &_FunctionAptActionLessThan,                    // 0x0F
    &_FunctionAptActionAnd,                         // 0x10
    &_FunctionAptActionOr,                          // 0x11
    &_FunctionAptActionNot,                         // 0x12
    &_FunctionAptActionStringEquals,                // 0x13
    &_FunctionAptActionStringLength,                // 0x14
    &_FunctionAptActionSubString,                   // 0x15
    &_FunctionAptActionStub,                        // 0x16
    &_FunctionAptActionPop,                         // 0x17
    &_FunctionAptActionToInteger,                   // 0x18
    &_FunctionAptActionStub,                        // 0x19
    &_FunctionAptActionStub,                        // 0x1A
    &_FunctionAptActionStub,                        // 0x1B
    &_FunctionAptActionGetVariable,                 // 0x1C
    &_FunctionAptActionSetVariable,                 // 0x1D
    &_FunctionAptActionStub,                        // 0x1E
    &_FunctionAptActionStub,                        // 0x1F
    &_FunctionAptActionSetTarget2,                  // 0x20
    &_FunctionAptActionStringAdd,                   // 0x21
    &_FunctionAptActionGetProperty,                 // 0x22
    &_FunctionAptActionSetProperty,                 // 0x23
    &_FunctionAptActionCloneSprite,                 // 0x24
    &_FunctionAptActionRemoveSprite,                // 0x25
    &_FunctionAptActionTrace,                       // 0x26
    &_FunctionAptActionStartDragMovie,              // 0x27
    &_FunctionAptActionStopDragMovie,               // 0x28
    &_FunctionAptActionStub,                        // 0x29
    &_FunctionAptActionThrow,                       // 0x2A
    &_FunctionAptActionCastOp,                      // 0x2B
    &_FunctionAptActionImplementsOp,                // 0x2C
    &_FunctionAptActionStub,                        // 0x2D
    &_FunctionAptActionStub,                        // 0x2E
    &_FunctionAptActionStub,                        // 0x2F
    &_FunctionAptActionRandom,                      // 0x30
    &_FunctionAptActionStub,                        // 0x31
    &_FunctionAptActionStub,                        // 0x32
    &_FunctionAptActionAsciiToChar,                 // 0x33
    &_FunctionAptActionGetTimer,                    // 0x34
    &_FunctionAptActionStub,                        // 0x35
    &_FunctionAptActionStub,                        // 0x36
    &_FunctionAptActionStub,                        // 0x37
    &_FunctionAptActionStub,                        // 0x38
    &_FunctionAptActionStub,                        // 0x39
    &_FunctionAptActionDelete,                      // 0x3A
    &_FunctionAptActionDelete2,                     // 0x3B
    &_FunctionAptActionDefineLocal,                 // 0x3C
    &_FunctionAptActionCallFunction,                // 0x3D
    &_FunctionAptActionReturn,                      // 0x3E
    &_FunctionAptActionModulo,                      // 0x3F
    &_FunctionAptActionNewObject,                   // 0x40
    &_FunctionAptActionDefineLocal2,                // 0x41
    &_FunctionAptActionInitArray,                   // 0x42
    &_FunctionAptActionInitObject,                  // 0x43
    &_FunctionAptActionTypeOf,                      // 0x44
    &_FunctionAptActionTargetPath,                  // 0x45
    &_FunctionAptActionEnumerate,                   // 0x46
    &_FunctionAptActionAdd2,                        // 0x47
    &_FunctionAptActionLessThan2,                   // 0x48
    &_FunctionAptActionEquals2,                     // 0x49
    &_FunctionAptActionToNumber,                    // 0x4A
    &_FunctionAptActionToString,                    // 0x4B
    &_FunctionAptActionPushDuplicate,               // 0x4C
    &_FunctionAptActionStackSwap,                   // 0x4D
    &_FunctionAptActionGetMember,                   // 0x4E
    &_FunctionAptActionSetMember,                   // 0x4F
    &_FunctionAptActionIncrement,                   // 0x50
    &_FunctionAptActionDecrement,                   // 0x51
    &_FunctionAptActionCallMethod,                  // 0x52
    &_FunctionAptActionNewMethod,                   // 0x53
    &_FunctionAptActionInstanceOf,                  // 0x54
    &_FunctionAptActionEnumerate2,                  // 0x55
    &_FunctionAptActionPushThis,                    // 0x56
    &_FunctionAptActionStub,                        // 0x57
    &_FunctionAptActionPushGlobal,                  // 0x58
    &_FunctionAptActionPush0,                       // 0x59
    &_FunctionAptActionPush1,                       // 0x5A
    &_FunctionAptActionCallFuncAndPop,              // 0x5B
    &_FunctionAptActionCallFuncSetVar,              // 0x5C
    &_FunctionAptActionCallMethodPop,               // 0x5D
    &_FunctionAptActionCallMethodSetVar,            // 0x5E
    &_FunctionAptActionStub,                        // 0x5F
    &_FunctionAptActionBitAnd,                      // 0x60
    &_FunctionAptActionBitOr,                       // 0x61
    &_FunctionAptActionBitXor,                      // 0x62
    &_FunctionAptActionBitLShift,                   // 0x63
    &_FunctionAptActionBitRShift,                   // 0x64
    &_FunctionAptActionStub,                        // 0x65
    &_FunctionAptActionStrictEquals,                // 0x66
    &_FunctionAptActionGreater,                     // 0x67
    &_FunctionAptActionStub,                        // 0x68
    &_FunctionAptActionExtends,                     // 0x69
    &_FunctionAptActionStub,                        // 0x6A
    &_FunctionAptActionStub,                        // 0x6B
    &_FunctionAptActionStub,                        // 0x6C
    &_FunctionAptActionStub,                        // 0x6D
    &_FunctionAptActionStub,                        // 0x6E
    &_FunctionAptActionStub,                        // 0x6F
    &_FunctionAptActionPushThisVariable,            // 0x70
    &_FunctionAptActionPushGlobalVariable,          // 0x71
    &_FunctionAptActionPushZeroSetVar,              // 0x72
    &_FunctionAptActionPushTrue,                    // 0x73
    &_FunctionAptActionPushFalse,                   // 0x74
    &_FunctionAptActionPushUndefined,               // 0x75
    &_FunctionAptActionPushNULL,                    // 0x76
    &_FunctionAptActionTraceStart,                  // 0x77
    &_FunctionAptActionStub,                        // 0x78
    &_FunctionAptActionStub,                        // 0x79
    &_FunctionAptActionStub,                        // 0x7A
    &_FunctionAptActionStub,                        // 0x7B
    &_FunctionAptActionStub,                        // 0x7C
    &_FunctionAptActionStub,                        // 0x7D
    &_FunctionAptActionStub,                        // 0x7E
    &_FunctionAptActionStub,                        // 0x7F
    &_FunctionAptActionStub,                        // 0x80
    &_FunctionAptActionGotoFrame,                   // 0x81
    &_FunctionAptActionStub,                        // 0x82
    &_FunctionAptActionGetUrl,                      // 0x83
    &_FunctionAptActionStub,                        // 0x84
    &_FunctionAptActionStub,                        // 0x85
    &_FunctionAptActionStub,                        // 0x86
    &_FunctionAptActionStoreRegister,               // 0x87
    &_FunctionAptActionDefineDictionary,            // 0x88
    &_FunctionAptActionStub,                        // 0x89
    &_FunctionAptActionStub,                        // 0x8A
    &_FunctionAptActionSetTarget,                   // 0x8B
    &_FunctionAptActionGotoLabel,                   // 0x8C
    &_FunctionAptActionStub,                        // 0x8D
    &_FunctionAptActionDefineFunction2,             // 0x8E
    &_FunctionAptActionTry,                         // 0x8F
    &_FunctionAptActionStub,                        // 0x90
    &_FunctionAptActionStub,                        // 0x91
    &_FunctionAptActionStub,                        // 0x92
    &_FunctionAptActionStub,                        // 0x93
    &_FunctionAptActionWith,                        // 0x94
    &_FunctionAptActionStub,                        // 0x95
    &_FunctionAptActionPush,                        // 0x96
    &_FunctionAptActionStub,                        // 0x97
    &_FunctionAptActionStub,                        // 0x98
    &_FunctionAptActionBranchAlways,                // 0x99
    &_FunctionAptActionGetUrl2,                     // 0x9A
    &_FunctionAptActionDefineFunction,              // 0x9B
    &_FunctionAptActionStub,                        // 0x9C
    &_FunctionAptActionBranchIfTrue,                // 0x9D
    &_FunctionAptActionCallFrame,                   // 0x9E
    &_FunctionAptActionGotoFrame2,                  // 0x9F
    &_FunctionAptActionStub,                        // 0xA0
    &_FunctionAptActionPushString,                  // 0xA1
    &_FunctionAptActionPushStringDictByte,          // 0xA2
    &_FunctionAptActionPushStringDictWord,          // 0xA3
    &_FunctionAptActionPushStringGetVar,            // 0xA4
    &_FunctionAptActionPushStringGetMember,         // 0xA5
    &_FunctionAptActionPushStringSetVar,            // 0xA6
    &_FunctionAptActionPushStringSetMember,         // 0xA7
    &_FunctionAptActionStub,                        // 0xA8
    &_FunctionAptActionStub,                        // 0xA9
    &_FunctionAptActionStub,                        // 0xAA
    &_FunctionAptActionStub,                        // 0xAB
    &_FunctionAptActionStub,                        // 0xAC
    &_FunctionAptActionStub,                        // 0xAD
    &_FunctionAptActionStringDictByteGetVar,        // 0xAE
    &_FunctionAptActionStringDictByteGetMember,     // 0xAF
    &_FunctionAptActionDictCallFuncPop,             // 0xB0
    &_FunctionAptActionDictCallFuncSetVar,          // 0xB1
    &_FunctionAptActionDictCallMethodPop,           // 0xB2
    &_FunctionAptActionDictCallMethodSetVar,        // 0xB3
    &_FunctionAptActionPushFloat,                   // 0xB4
    &_FunctionAptActionPushByte,                    // 0xB5
    &_FunctionAptActionPushWord,                    // 0xB6
    &_FunctionAptActionPushDWord,                   // 0xB7
    &_FunctionAptActionBranchIfFalse,               // 0xB8
    &_FunctionAptActionStub,                        // 0xB9
    &_FunctionAptActionStub,                        // 0xBA
    &_FunctionAptActionStub,                        // 0xBB
    &_FunctionAptActionStub,                        // 0xBC
    &_FunctionAptActionStub,                        // 0xBD
    &_FunctionAptActionStub,                        // 0xBE
    &_FunctionAptActionStub,                        // 0xBF
    &_FunctionAptActionStub,                        // 0xC0
    &_FunctionAptActionStub,                        // 0xC1
    &_FunctionAptActionStub,                        // 0xC2
    &_FunctionAptActionStub,                        // 0xC3
    &_FunctionAptActionStub,                        // 0xC4
    &_FunctionAptActionStub,                        // 0xC5
    &_FunctionAptActionStub,                        // 0xC6
    &_FunctionAptActionStub,                        // 0xC7
    &_FunctionAptActionStub,                        // 0xC8
    &_FunctionAptActionStub,                        // 0xC9
    &_FunctionAptActionStub,                        // 0xCA
    &_FunctionAptActionStub,                        // 0xCB
    &_FunctionAptActionStub,                        // 0xCC
    &_FunctionAptActionStub,                        // 0xCD
    &_FunctionAptActionStub,                        // 0xCE
    &_FunctionAptActionStub,                        // 0xCF
    &_FunctionAptActionStub,                        // 0xD0
    &_FunctionAptActionStub,                        // 0xD1
    &_FunctionAptActionStub,                        // 0xD2
    &_FunctionAptActionStub,                        // 0xD3
    &_FunctionAptActionStub,                        // 0xD4
    &_FunctionAptActionStub,                        // 0xD5
    &_FunctionAptActionStub,                        // 0xD6
    &_FunctionAptActionStub,                        // 0xD7
    &_FunctionAptActionStub,                        // 0xD8
    &_FunctionAptActionStub,                        // 0xD9
    &_FunctionAptActionStub,                        // 0xDA
    &_FunctionAptActionStub,                        // 0xDB
    &_FunctionAptActionStub,                        // 0xDC
    &_FunctionAptActionStub,                        // 0xDD
    &_FunctionAptActionStub,                        // 0xDE
    &_FunctionAptActionStub,                        // 0xDF
    &_FunctionAptActionStub,                        // 0xE0
    &_FunctionAptActionStub,                        // 0xE1
    &_FunctionAptActionStub,                        // 0xE2
    &_FunctionAptActionStub,                        // 0xE3
    &_FunctionAptActionStub,                        // 0xE4
    &_FunctionAptActionStub,                        // 0xE5
    &_FunctionAptActionStub,                        // 0xE6
    &_FunctionAptActionStub,                        // 0xE7
    &_FunctionAptActionStub,                        // 0xE8
    &_FunctionAptActionStub,                        // 0xE9
    &_FunctionAptActionStub,                        // 0xEA
    &_FunctionAptActionStub,                        // 0xEB
    &_FunctionAptActionStub,                        // 0xEC
    &_FunctionAptActionStub,                        // 0xED
    &_FunctionAptActionStub,                        // 0xEE
    &_FunctionAptActionStub,                        // 0xEF
    &_FunctionAptActionStub,                        // 0xF0
    &_FunctionAptActionStub,                        // 0xF1
    &_FunctionAptActionStub,                        // 0xF2
    &_FunctionAptActionStub,                        // 0xF3
    &_FunctionAptActionStub,                        // 0xF4
    &_FunctionAptActionStub,                        // 0xF5
    &_FunctionAptActionStub,                        // 0xF6
    &_FunctionAptActionStub,                        // 0xF7
    &_FunctionAptActionStub,                        // 0xF8
    &_FunctionAptActionStub,                        // 0xF9
    &_FunctionAptActionStub,                        // 0xFA
    &_FunctionAptActionStub,                        // 0xFB
    &_FunctionAptActionStub,                        // 0xFC
    &_FunctionAptActionStub,                        // 0xFD
    &_FunctionAptActionStub,                        // 0xFE
    &_FunctionAptActionStub,                        // 0xFF
};
