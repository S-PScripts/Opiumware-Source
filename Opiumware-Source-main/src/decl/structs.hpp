#pragma once
#include <vector>
#include <queue>
#include <mutex>
#include <memory>
#include <unordered_map>
#include "dependencies/luau/VM/include/lua.h"
#include "dependencies/imgui/imgui.h"
#include "dependencies/IXWebSocket/ixwebsocket/IXWebSocket.h"
#include "obfuscation/ObfuscateV2.h"

namespace Structures
{
	struct SlotBase;

	struct LiveThreadRef
	{
		uintptr_t padding[3]; // 0x0, 0x8, 0x10
		uintptr_t unk = -1; // 0x18
		uintptr_t padding1; // 0x20
		lua_State *Thread; // 0x28
		int ThreadRef;	   // 0x30
		int FunctionRef;   // 0x34
	};

	struct WeakThreadRef
	{
		uintptr_t padding;		   // 0x0
		uintptr_t padding1;		   // 0x8
		WeakThreadRef *previous;   // 0x10
		WeakThreadRef *next;	   // 0x18
		LiveThreadRef *LiveThread; // 0x20
		uintptr_t node;			   // 0x28
	};

    struct ObjectRef {
   		Structures::LiveThreadRef *LiveThreadRef;       
	    std::__shared_weak_count* wc;
	};

	struct WeakFunctionRef
	{
		int FunctionId;
	};

	struct WeakObjectRef
	{
		void *vftable; // 0x0
		uint32_t state; // 0x8
		uint32_t padding; // 0xC
		LiveThreadRef *LiveThread; // 0x10
		std::__shared_weak_count *WeakCount; // 0x18
	};

	enum ItemType : uint32_t
	{
		ItemTypeEnd = 0x0,
		ItemTypeDelete = 0x1,
		ItemTypeNew = 0x2,
		ItemTypeChangeProperty = 0x3,
		ItemTypeMarker = 0x4,
		ItemTypePing = 0x5,
		ItemTypePingBack = 0x6,
		ItemTypeEventInvocation = 0x7,
		ItemTypeRequestCharacter = 0x8,
		ItemTypeRocky = 0x9,
		ItemTypeCFrameAcknowledgement = 0xA,
		ItemTypeJoinData = 0xB,
		ItemTypeUpdateClientQuota = 0xC,
		ItemTypeStreamData = 0xD,
		ItemTypeRegionRemoval = 0xE,
		ItemTypeInstanceRemoval = 0xF,
		ItemTypeTag = 0x10,
		ItemTypeStats = 0x11,
		ItemTypeHash = 0x12,
		ItemTypeResolveDeferredTree = 0x13,
		ItemTypeStreamDataInfo = 0x14,
		ItemTypeChangeAttribute = 0x15,
		ItemTypeJoinDataV2 = 0x16,
		ItemTypeStreamTerrain = 0x17,
		ItemTypeStreamPrefetchInfo = 0x18,
		ItemClientQoutaStreamUpdate = 0x19,
		ItemClientQos = 0x1F,
		ItemDeferredSharedString = 0x22,
		ItemStreamPinData = 0x25
	};

	struct SystemAddress
	{
		struct PeerId
		{
			int PeerIdValue;
		};

		PeerId RemoteId;
		uintptr_t padding[6];
		unsigned int Data; // 0x38
	};

	struct RaknetPacket
	{
		uint8_t *data;
		int size;
	};

	enum PacketPriority : uint32_t
	{
		IMMEDIATE_PRIORITY = 0x0,
		HIGH_PRIORITY = 0x1,
		MEDIUM_PRIORITY = 0x2,
		LOW_PRIORITY = 0x3,
		NUMBER_OF_PRIORITIES = 0x4
	};

	enum PacketReliability : uint32_t
	{
		UNRELIABLE = 0x0,
		UNRELIABLE_SEQUENCED = 0x1,
		RELIABLE = 0x2,
		RELIABLE_ORDERED = 0x3,
		RELIABLE_SEQUENCED = 0x4,
		UNRELIABLE_WITH_ACK_RECEIPT = 0x5,
		RELIABLE_WITH_ACK_RECEIPT = 0x6,
		RELIABLE_ORDERED_WITH_ACK_RECEIPT = 0x7,
		NUMBER_OF_RELIABILITIES = 0x8
	};

	struct ConnectionData
	{
		uintptr_t padding;				   // 0x0
		SlotBase *Root;					   // 0x8
		uintptr_t IsNonWaitConnection;	   // 0x10
		uintptr_t padding1[4];			   // 0x18, 0x20, 0x28, 0x30
		LiveThreadRef *WaitConnectionSlot; // 0x38
		uintptr_t padding2[4];			   // 0x40, 0x48, 0x50, 0x58
		LiveThreadRef *LuaConnectionSlot;  // 0x60
		uintptr_t padding3[5];			   // 0x68, 0x70, 0x78, 0x80, 0x88, 0x90, 0x98
		char padding4[5];				   // 0x9D
		bool IsOnce;					   // 0xA1
	};

	struct FunctionScriptSlot
	{
		uintptr_t padding[6];			   // 0, 0x8, 0x10, 0x18, 0x20, 0x28
		ConnectionData *Data;			   // 0x30
		LiveThreadRef *WaitConnectionSlot; // 0x38
		uintptr_t padding2[4];			   // 0x48, 0x50, 0x58, 0x60
		LiveThreadRef *LuaConnectionSlot;  // 0x68
		uintptr_t padding3[5];			   // 0x70, 0x78, 0x80, 0x89, 0x90
		char padding4[5];				   // 0x95
		bool IsOnce;					   // 0x99
	};

	struct SlotInfo
	{
		int strong;
		int weak;
		SlotBase *head;
	};

	struct SlotBase
	{
		int strong;
		int weak;
		void (*CallSignal)(SlotBase *connection);
		SlotBase *Next;	   // 0x10
		uintptr_t padding; // 0x18
		SlotInfo *State;   // 0x20
		void (*DestroySignal)(SlotBase *connection);
		ConnectionData *Data;					// 0x30
		FunctionScriptSlot *FunctionScriptSlot; // 0x38
		uintptr_t FunctionScriptSlotRefCount;	// 0x40
	};

	struct SignalConnectionBridge
	{
		SlotBase *Signal;	 // 0
		SlotInfo *State;	 // 0x8
		uintptr_t Metatable; // 0x10
		uintptr_t Root;		 // 0x18
	};

	struct SharedString
	{
		uintptr_t padding[2];
		std::string SharedString; // 0x10
	};

	struct SharedStringARM64
	{
		SharedString value[4]; // 0, 0x8, 0x10, 0x18
	};

	struct Descriptor
	{
		void *vftable;
		std::string &Name;
	};

	struct Type : Descriptor
	{
		std::string &Tag;
		const uint32_t ReflectionType;
		bool isFloat;
		bool isNumber;
		bool isEnum;
		bool isOptional;
	};

	struct TypeHolder
	{
		void (*Construct)(const char *, char *);
		void (*MoveConstruct)(char *, char *);
		void (*Destruct)(char *);
	};

	struct ClassDescriptor
	{
		void *vftable;
		std::string &ClassName;
	};

	struct MemberDescriptor
	{
		void *vftable;            // 0x0
		std::string &category;    // 0x8
		uintptr_t unk;          // 0x10
		uintptr_t unk1;          // 0x18
		uintptr_t unk2;          // 0x20
		uintptr_t unk3;          // 0x28
		ClassDescriptor *ClassDescriptor;   // 0x30
	};

	enum WhiteListItem : uint32_t
	{
		kNotInList          = 0x0,
		kInList             = 0x1,
		kHumanoid           = 0x2,
		kSimulatingHumanoid = 0x3,
		kAnimation          = 0x4,
		kPlayer             = 0x5,
		kSound              = 0x6,
		kUpdating           = 0x7,
		kVehicleSeat        = 0x8,
		kSkateboardPlatform = 0x9,
		kTeamCreate         = 0xA,
		kNetworkOwner       = 0xB
	};

	namespace EventSource
	{
		enum EventTargetInclusion : uint32_t
		{
			OnlyTarget = 0x0,
			ExcludeTarget = 0x1
		};

		struct RemoteEventInvocationTargetOptions
		{
			const SystemAddress *Target;
			EventTargetInclusion IsExcludeTarget;
		};
	};

	struct Variant
	{
		struct Storage
		{
			const TypeHolder *Holder;
			const char Data[0x40];
		};

		const Type *Type;
		Storage Value;
	};

	struct SignatureDescriptor
	{
		struct Argument
		{
			std::string *Name;
			Type *Type;
			uintptr_t InstanceType;
			Variant *DefaultValue;
			const char __PADDING[0x48];
		};

		struct Result
		{
			Type *Type;
			uintptr_t InstanceType;
		};
		std::vector<Argument> arguments;
		std::vector<Result> results;
	};

	struct WebResponse
	{
		bool ResponseSuccess = false;
		bool Success = false;
		long StatusCode = 0;
		std::string ResponseBody;
		std::unordered_map<std::string, std::string> Headers;
		std::unordered_map<std::string, std::string> Cookies;
	};
	
	enum class ConnectState
    {
        Pending,
        Open,
        Failed
    };

    struct WSConnection
    {
        int Id = 0;
        lua_State *OwnerThread = nullptr;
        std::shared_ptr<ix::WebSocket> Socket;
        std::mutex Mutex;
        std::condition_variable Condition;
        ConnectState State = ConnectState::Pending;
        std::string Error;
        bool Opened = false;
        bool Connected = false;
        bool Closed = false;
        bool CloseQueued = false;
        bool ManualCloseRequested = false;
        int OwnerThreadRef = 0;
        int WrapperRef = 0;
    };

	struct AbstractBitStream;
	struct Nested
	{
		void (*fn0)(AbstractBitStream*);
		void (*Dtr)(AbstractBitStream*);
		uint8_t* (*GetData)(AbstractBitStream*);   
		unsigned int (*GetNumberOfBytesUsed)(AbstractBitStream*); 
	};

	struct AbstractBitStream
	{
		Nested* Vftable;  
		bool IsJoinData;  
		char pad_0x09[0x7];

		uint8_t* Data;     
		std::vector<uint8_t> DataVector; // 0x18
		uint32_t Bytes;
		uint32_t pad_0x34;
		size_t ReadOffset;      // 0x38	
   
		inline uint8_t *GetData()
		{
			return (Vftable && Vftable->GetData) ? Vftable->GetData(this) : Data;
		}

		inline unsigned int GetNumberOfBytesUsed()
		{
			if (Vftable && Vftable->GetNumberOfBytesUsed)
				return Vftable->GetNumberOfBytesUsed(this);
			return static_cast<unsigned int>(DataVector.size());
		}

		inline uint8_t ReadUint8()
		{
			uint8_t *Data = GetData();
			unsigned int Size = GetNumberOfBytesUsed();
			if (!Data || ReadOffset >= Size)
				return 0;
			return Data[ReadOffset++];
		}

		inline uint32_t ReadUint32BE()
		{
			uint32_t V = 0;
			for (int I = 0; I < 4; ++I)
				V = (V << 8) | ReadUint8();
			return V;
		}

		inline uint32_t ReadUint32LE()
		{
			uint32_t V = 0;
			for (int I = 0; I < 4; ++I)
				V |= static_cast<uint32_t>(ReadUint8()) << (I * 8);
			return V;
		}

		inline uint64_t ReadUint64BE()
		{
			uint64_t V = 0;
			for (int I = 0; I < 8; ++I)
				V = (V << 8) | ReadUint8();
			return V;
		}

		inline float ReadFloat32BE()
		{
			uint32_t Bits = ReadUint32BE();
			float Out = 0.0f;
			memcpy(&Out, &Bits, sizeof(Out));
			return Out;
		}
	};

}
