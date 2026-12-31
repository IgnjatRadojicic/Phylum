
// Include
#include "server.h"

#include "crashreport.h"

#include "blaze/component/gamemanagercomponent.h"

#include "sporenet/instance.h"
#include "sporenet/user.h"
#include "sporenet/creature.h"

#include "utils/functions.h"

#include "game/config.h"
#include "game/instance.h"
#include "game/missionend.h"
#include "game/newitems.h"
#include "game/botaccounts.h"
#include "game/actionevents.h"
#include "game/objectmanager.h"
#include "game/serverevent.h"
#include "game/catalyst.h"
#include "utils/log.h"

#include <glm/gtx/euler_angles.hpp>

#include <MessageIdentifiers.h>
#include <RakSleep.h>
#include <RakNetTypes.h>
#include <BitStream.h>
#include <GetTime.h>

#include <time.h>
#include <iomanip>
#include <iostream>
#include <algorithm>
#include <tuple>
#include <utility>
#include <array>
#include <bit>
#include <map>
#include <ranges>

// TODO: Use broadcast to send packets instead of loops

/*
	Objective list (will describe how to use later)
		FinishLevelQuickly
		DontUseHealthObelisks
		DoDamageOften
		EnemyHealthRegen
		TouchAllObelisks
		DefeatAllMonsters
		HugeDamage
		LootCrystals
		DestroyAllDestructables
		StayAlive
		PlayerHealthDrain
		NoSlowing
		DefeatSameType
*/

/*
	graphics states
		dead
		fired
		unblocked
		slide_in
		boss_1
		acunit_large_interactable_start
		fired_1
		fired_2
		fired_3

	animation states
		obelisk_activate
		cast_treeoflife
		pickup
		ctd_boss_tc_minion_drop_in
		lf_shroomtempest_basic_a
		lf_shroomtempest_basic_b
*/

// TEMPORARY VARIABLES, TESTING ONLY!
static bool teleportMovement = false;

// Milliseconds before RakNet gives up a connection that no longer answers.
static constexpr uint32_t waitForEver = 0xFFFFFFFF;
static constexpr uint32_t waitInParty = 30000;
static constexpr uint32_t waitForHello = 10000;
// More than a match has places: one who comes back may be there twice for a moment, and strangers come and go.
static constexpr uint16_t mostConnections = 8;

// RakNet
namespace RakNet {
	// Debug
	void WriteDebugData(RakNet::BitStream& stream, size_t length) {
		constexpr std::array<uint8_t, 8> bytes { 0x01, 0x23, 0x45, 0x67, 0x89, 0xAB, 0xCD, 0xEF };
		constexpr size_t bytesMask = bytes.size() - 1;
		for (size_t i = 0; i < length; ++i) {
			Write<uint8_t>(stream, bytes[i & bytesMask]);
		}
	}

	void PrintDebugStream(RakNet::BitStream& stream) {
		auto bytes = bits_to_bytes(stream.GetNumberOfUnreadBits());
		auto bytesMinusOne = bytes - 1;

		uint8_t value;
		for (uint32_t i = 0; i < bytes; ++i) {
			stream.Read<uint8_t>(value);
			std::cout << "0x" << std::hex << (int)value << std::dec;
			if (i != bytesMinusOne) {
				std::cout << ", ";
			}
		}

		std::cout << std::endl;
	}

	enum GType : uint8_t {
		Unknown = 0,
		Tutorial,				// 0x01
		Chain,					// 0x02
		Arena,					// 0x03
		KillRace,				// 0x04
		Juggernaut,				// 0x05
		QuickPlay,				// 0x06
		DirectEntry				// 0x07
	};

	enum GState : uint32_t {
		Invalid = 0xFFFFFFFF,
		Start = 0,

		Boot = Start,			// 0x00
		Login,					// 0x01
		Spaceship,				// 0x02
		Editor,					// 0x03
		LevelEditor,			// 0x04
		PreDungeon,				// 0x05
		Dungeon,				// 0x06
		Observer,				// 0x07
		Cinematic,				// 0x08
		Spectator,				// 0x09
		Replay,					// 0x0A
		ChainVoting,			// 0x0B
		ChainCashOut,			// 0x0C
		GameOver,				// 0x0D
		Quit,					// 0x0E
		ArenaLobby,				// 0x0F
		ArenaRoundResults,		// 0x10
		JuggernautLobby,		// 0x11
		JuggernautResults,		// 0x12
		KillRaceLobby,			// 0x13
		KillRaceResults,		// 0x14

		Count					// 0x15
	};

	// Server
	Server::Server(Game::Instance& game) : mGame(game) {
		// Nothing?
	}

	Server::~Server() {
		stop();
	}

	bool Server::start(const std::string& address, uint16_t port) {
		// Opened before anybody hears that the level has begun, and not on its thread: only here can it still be refused.
		auto peer = MakePeer();
		peer->SetTimeoutTime(waitForEver, UNASSIGNED_SYSTEM_ADDRESS);
#ifdef PACKET_LOGGING
		peer->AttachPlugin(&mLogger);
#endif

		// Before Startup: the client may ask to join as soon as the port opens, and gives up for good
		// when RakNet answers that it takes no connections yet.
		peer->SetMaximumIncomingConnections(mostConnections);

		// RakNet knows IPv4 only, and copies the address into a field of fixed size without looking at its length.
		SocketDescriptor socketDescriptor(port, nullptr);
		if (address.size() >= std::size(socketDescriptor.hostAddress)) {
			std::cout << "Could not open the level's port: no IPv4 address." << std::endl;
			return false;
		}
		std::ranges::copy(address, socketDescriptor.hostAddress);
		socketDescriptor.hostAddress[address.size()] = '\0';
		if (!peer->Startup(mostConnections, 10, &socketDescriptor, 1)) {
			std::cout << std::format("Could not open the level's port {} on {}.", port, address) << std::endl;
			return false;
		}

		peer->SetOccasionalPing(true);
		// peer->SetUnreliableTimeout(1000);
		peer->SetUnreliableTimeout(0);
		mSelf = std::move(peer);

		mThread = std::thread([this] {
			CrashReport::GuardThread();
			// For the scripts: Lua's math.random uses rand(), which begins the same on every start.
			utils::random::seed(std::random_device{}());
			std::unique_lock<std::mutex> taskUniqueLock(mTaskMutex, std::defer_lock);
			while (is_running()) {
				// Run without the lock: a task may add another, or wait for an account the web server is using.
				taskUniqueLock.lock();
				auto tasks = std::exchange(mTasks, {});
				taskUniqueLock.unlock();
				for (; !tasks.empty(); tasks.pop()) {
					tasks.front()();
				}

				if (mGame.ServerUpdate()) {
					run_one();
				}
				DismissStrangers();
				if (!mIsOver) {
					SeatBots();
					LetBotsFollow();
					LeaveLateBehind();
					TakeSteps(); // Somebody may have left whom the others waited for
				}
				UpdatePendingCasts();
				UpdatePursuitReminders();

				if (mGame.Update()) {
					// Loop clients instead of using broadcasting to get separate client data
					const auto& gameStateData = mGame.GetStateData();
					for (const auto& [_, client] : mClients) {
						auto& clientGameStateData = client->GetGameStateData();
						clientGameStateData.var = gameStateData.var;
						clientGameStateData.type = gameStateData.type;

						SendGameState(client, clientGameStateData);
					}
				}

				RakSleep(1);
			}
		});
		return true;
	}

	PeerPtr Server::stop() {
		{
			std::lock_guard<std::mutex> lock(mMutex);
			mRunning = false;
		}

		if (mThread.joinable()) {
			mThread.join();
		}
#ifdef PACKET_LOGGING
		if (mSelf) {
			mSelf->DetachPlugin(&mLogger); // It goes with this server, the peer a little later
		}
#endif
		return std::move(mSelf);
	}

	bool Server::is_running() {
		std::lock_guard<std::mutex> lock(mMutex);
		return mRunning;
	}

	void Server::run_one() {
		for (Packet* packet = mSelf->Receive(); packet; mSelf->DeallocatePacket(packet), packet = mSelf->Receive()) {
			Take(packet);
		}

		mInStream.Reset();
	}

	void Server::ReceiveOffline(std::span<uint8_t> bytes) {
		Packet packet {};
		packet.data = bytes.data();
		packet.length = static_cast<unsigned int>(bytes.size());
		packet.bitSize = static_cast<BitSize_t>(bytes.size() * 8);
		Take(&packet);
		mInStream.Reset();
	}

	void Server::Take(Packet* packet) {
		const auto GetPacketIdentifier = [this]() -> MessageID {
			uint8_t message = 0xFF;
			if (mInStream.GetData()) {
				mInStream.Read<uint8_t>(message);
				if (message == ID_TIMESTAMP) {
					constexpr auto timestampSize = sizeof(MessageID) + sizeof(RakNetTime);
					message = 0xFF;
					if ((mInStream.GetNumberOfUnreadBits() >> 3) >= timestampSize) {
						mInStream.IgnoreBytes(timestampSize - 1);
						mInStream.Read<uint8_t>(message);
					}
				}
			} else {
				message = 0xFF;
			}
			return message;
		};

		mInStream = BitStream(packet->data, packet->bitSize >> 3, false);

		uint8_t packetType = GetPacketIdentifier();
		if (packetType < ID_USER_PACKET_ENUM) {
			ParseRakNetPackets(packet, packetType);
		} else {
			ParseSporeNetPackets(packet, packetType);
		}
	}

	void Server::add_task(std::function<void(void)> task) {
		std::lock_guard<std::mutex> lock(mTaskMutex);
		mTasks.push(std::move(task));
	}

	void Server::add_client_task(uint8_t id, PacketID packet) {
		std::lock_guard<std::mutex> lock(mTaskMutex);
		mTasks.push([this, id, packet] {
			const auto& client = mClients.begin()->second;
			if (!client) {
				return;
			}

			const auto& player = client->GetPlayer();
			if (!player) {
				return;
			}

			// DEBUG //
			static bool collisionTest = false;
			///////////

			switch (packet) {
				case PacketID::ReloadLevel:
					SendReloadLevel(client);
					break;

				case PacketID::PhysicsChanged:
					SendPhysicsChanged(client, player->GetDeployedCharacterObject(), collisionTest);
					collisionTest = !collisionTest;
					break;

				case PacketID::ServerEvent: {
					/*
						Client event ids (quotes = voiceover, parenthesis = text)
							0x6a72be7d (This ability requires a target.)
							0x566c721b "Overdrive not charged"
							0x4995368f - PlayerReady
							0x502a2d7e (when rolling for loot)
							0x53b598f9 - PlayerCashOut
							0x57ccfce5 (Teleporters are deactivated in the presence of Darkspore.)
							0x615f3861 - drop loot for player at textValue index?
							0x62c30464 - PlayerDeath
							0x46c0bc39 (Switching is unavailable.)
							0x414b80b8 - PlayerFreed
							0x459e0873 - PlayerLeftGame
							0x38c1d4be (Invalid target area.)
							0x38571612 (Cannot switch to a hero that has perished.)
							0x28e9b8ec "Warning, final hero"
							0x0bedbf7f "Ally reconnected"
							0x17162dc8 (Insufficient power.)
							0x1d42121d - HordeIncoming (Horde incoming!)
							0x71e2bc36 - PlayerUnlockedSecondCreature (Enemies of the same type as your hero will deal DOUBLE damage with their attacks.)
							0x6ea4091e (when picking up a catalyst?)
							0x6f8812d2 - PlayerTrapped
							0xa717f30b something with lootInstanceId
							0x8d5ab239 - PlayerEnteredTunnel
							0x72b1fc37 - HealthLow
							0x865593d9
							0x8047eaf4 (Horde defeated!)
							0xa5f61911 (That ability is not ready.)
							0xa2bc2e34 (Hero switching is on cooldown.)
							0xe7be61b3 - PlayerExitedTunnel
							0xf7da68a5 - GameOver
							0xd55fa389 "Power reserves low"
							0xad451342 - OverdriveReady
							0xd30b856c "Ally disconnected
							0xbe855f87 (Squad ability is unavailable. That squad member has perished.)
					*/
					break;
				}

				case PacketID::LabsPlayerUpdate: {
					player->SetUpdateBits(
						labsPlayerBits::CharacterMask |
						labsPlayerBits::CrystalMask |
						labsPlayerBits::PlayerBits
					);

					SendLabsPlayerUpdate(client, player);
					player->ResetUpdateBits();
					break;
				}

				case PacketID::ObjectUpdate: {
					auto playerObject = player->GetCharacterObject(0);
					if (playerObject) {
						playerObject->SetScale(2);
						// objectData.mLinearVelocity = glm::vec3(5.f, 5.f, 5.f);
						SendObjectUpdate(client, playerObject);
					}

					break;
				}

				case PacketID::DirectorState: {
					cAIDirector director;
					director.mBossId = player->GetCharacterObject(0)->GetId();
					director.mbBossSpawned = true;

					SendDirectorState(client, director);
					break;
				}

				case PacketID::DebugPing: {
					SendDebugPing(client);
					break;
				}

				default:
					teleportMovement = !teleportMovement;
					break;
			}
		});
	}

	Game::Instance& Server::GetGame() {
		return mGame;
	}

	void Server::ParseRakNetPackets(Packet* packet, uint8_t packetType) {
		switch (packetType) {
			case ID_DISCONNECTION_NOTIFICATION: {
				RemoveClient(packet);
				std::cout << "ID_DISCONNECTION_NOTIFICATION from " << packet->systemAddress.ToString(true) << std::endl;
				break;
			}

			case ID_NEW_INCOMING_CONNECTION: {
				OnNewIncomingConnection(packet);
				break;
			}

			case ID_CONNECTION_REQUEST: {
				std::cout << "Trying to connect to RakNet" << std::endl;
				break;
			}

			case ID_INCOMPATIBLE_PROTOCOL_VERSION: {
				std::cout << "ID_INCOMPATIBLE_PROTOCOL_VERSION" << std::endl;
				break;
			}

			case ID_CONNECTION_LOST: {
				const auto client = GetClient(packet);
				RemoveClient(packet);
				if (const auto user = client ? client->GetUser() : nullptr) {
					Blaze::GameManagerComponent::SignOutLost(user->get_id(), mGame.GetId());
				}
				std::cout << "ID_CONNECTION_LOST from " << packet->systemAddress.ToString(true) << std::endl;
				break;
			}

			default: {
				std::cout << "Unhandled RakNet packet: " << (int)packetType << std::endl;
				break;
			}
		}
	}

	void Server::ParseSporeNetPackets(Packet* packet, uint8_t packetType) {
		auto client = GetClient(packet);
		if (!client) {
			// Drop connection?
			return;
		}
		if (!client->GetPlayer() && static_cast<PacketID>(packetType) != PacketID::HelloPlayerRequest) {
			return;
		}
		if (mLogsPackets) {
			std::cout << std::format("Received packet '{}', length: 0x{:02X}", to_string(static_cast<PacketID>(packetType)), packet->bitSize >> 3) << std::endl;
		}
		switch (static_cast<PacketID>(packetType)) {
			case PacketID::HelloPlayerRequest: {
				OnHelloPlayerRequest(client);
				break;
			}

			case PacketID::PlayerStatusUpdate: {
				OnPlayerStatusUpdate(client);
				break;
			}

			case PacketID::ActionCommandMsgs: {
				OnActionCommandMsgs(client);
				break;
			}

			case PacketID::ChainPlayerMsgs: {
				OnChainPlayerMsgs(client);
				break;
			}

			case PacketID::ArenaPlayerMsgs: {
				OnArenaPlayerMsgs(client);
				break;
			}

			case PacketID::CrystalDragMessage: {
				OnCrystalDragMessage(client);
				break;
			}

			case PacketID::LootDropMessage: {
				OnLootDropMessage(client);
				break;
			}

			case PacketID::DebugPing: {
				OnDebugPing(client);
				break;
			}

			default: {
				std::cout << "Unknown packet id: 0x" << std::hex << static_cast<int32_t>(packetType) << std::dec << std::endl;
				break;
			}
		}
	}

	ClientPtr Server::AddClient(Packet* packet) {
		if (packet) {
			auto [it, isNew] = mStrangers.try_emplace(packet->systemAddress);
			if (isNew) {
				it->second = std::make_shared<Client>(*this, it->first);
				it->second->mConnectedAt = utils::get_milliseconds();
			}
			return it->second;
		}
		return nullptr;
	}

	void Server::RemoveClient(Packet* packet) {
		if (packet) {
			const auto client = GetClient(packet);
			const bool wasPlaying = mClients.erase(packet->systemAddress) != 0;
			mStrangers.erase(packet->systemAddress);
			mReturning.erase(packet->systemAddress);

			// The others play on without them. Alone, the level stands still until its player is back or leaves.
			if (wasPlaying && client->GetPlayer() && GetPeople() != 0) {
				mGame.OnConnectionLost(client->GetUser()->get_id());
			}
		}
	}

	void Server::DismissStrangers() {
		const auto now = utils::get_milliseconds();
		for (const auto& stranger : std::views::values(std::map(mStrangers))) {
			if (now - stranger->mConnectedAt > waitForHello) {
				std::cout << "Turned away a connection from " << stranger->mSystemAddress.ToString(false) << ": it does not say who it is." << std::endl;
				Disconnect(stranger);
			}
		}
	}

	void Server::Disconnect(const ClientPtr& client) {
		// Its own copy: the caller's may be the one in the map.
		const auto address = client->mSystemAddress;
		mSelf->CloseConnection(address, true);
		mClients.erase(address);
		mStrangers.erase(address);
		mReturning.erase(address);
	}

	ClientPtr Server::GetClient(Packet* packet) const {
		if (packet) {
			for (const auto* clients : { &mClients, &mStrangers, &mReturning }) {
				if (const auto it = clients->find(packet->systemAddress); it != clients->end()) {
					return it->second;
				}
			}
		}
		return nullptr;
	}

	ClientPtr Server::GetClient(uint8_t id) const {
		for (const auto& [_, client] : mClients) {
			if (client->GetId() == id) {
				return client;
			}
		}
		return nullptr;
	}

	void Server::ConnectOffline(const SporeNet::UserPtr& user, PacketObserver observer) {
		auto client = std::make_shared<Client>(*this, SystemAddress());
		client->mId = 0;
		client->mUser = user;
		client->mPlayer = mGame.AddPlayer(user, client->mId);
		if (!mSelf) {
			mSelf = MakePeer(); // Never started, but whoever is turned away has to be sent away by somebody
		}
		mClients.emplace(SystemAddress(), client);
		mPacketObserver = std::move(observer);
	}

	// Everything is news that is told once: an object made, moved or gone. Lost, it stayed wrong for good: a hero
	// whose starting place got lost in the rush of a first load stood at 0, 0, 0, in the middle of the tutorial.
	constexpr PacketReliability delivery = RELIABLE_ORDERED;

	void Server::Send(BitStream& stream, const ClientPtr& client) {
		if (client->IsBot()) {
			return;
		}
		if (mPacketObserver) {
			stream.ResetReadPointer();

			PacketID packetType;
			stream.Read(packetType);
			mPacketObserver(to_string(packetType));
			return;
		}

		mSelf->Send(&stream, HIGH_PRIORITY, delivery, 0, client->mSystemAddress, false);
		if (!mLogsPackets) {
			return;
		}
		stream.ResetReadPointer();
		PacketID packetType;
		stream.Read(packetType);
		if (packetType != PacketID::ObjectiveUpdated && packetType != PacketID::GameState) {
			std::cout << std::format("Sent packet '{}'", to_string(packetType)) << std::endl;
		}
	}

	void Server::SendBroadcast(BitStream& stream) {
		mSelf->Send(&stream, HIGH_PRIORITY, delivery, 0, UNASSIGNED_SYSTEM_ADDRESS, true);
	}

	void Server::OnNewIncomingConnection(Packet* packet) {
		const auto& client = AddClient(packet);
		if (!client) {
			std::cout << "OnNewIncomingConnection: Unknown client tried to connect." << std::endl;
			return;
		}

		if (!mGame.GetRoster().HasAddress(client->mSystemAddress.ToString(false))) {
			Disconnect(client);
			return;
		}

		client->SetGameState(GameState::Spaceship);

		// Read but ignore
		SystemAddress systemAddress;
		mInStream.Read(systemAddress);

		std::array<SystemAddress, MAXIMUM_NUMBER_OF_INTERNAL_IDS> mySystemAddress;
		for (decltype(auto) address : mySystemAddress) {
			mInStream.Read(address);
		}

		RakNetTime pongTime;
		mInStream.Read(pongTime);

		RakNetTime time;
		mInStream.Read(time);
		//

		std::cout << "Player connected!" << std::endl;
		std::cout << pongTime << ", " << time << std::endl << std::endl;

		SendConnected(client);
	}

	void Server::OnHelloPlayerRequest(const ClientPtr& client) {
		// Set user
		uint64_t blazeId;
		Read(mInStream, blazeId);

		if (client->GetPlayer()) {
			std::cout << "A player said hello again." << std::endl;
			return;
		}

		// The game only names a player. What shows that it is theirs: they are in this match, and signed in from there.
		const auto user = SporeNet::Get().GetUserManager().GetUserById(blazeId);
		const std::string address = client->mSystemAddress.ToString(false);
		const auto place = user ? mGame.GetRoster().Enter(user->get_id(), address) : std::nullopt;
		if (!place) {
			std::cout << "Turned away a connection from " << address << ": it is not from a player of this match." << std::endl;
			Disconnect(client);
			return;
		}

		// While others play, a second connection of the same player is one who comes back: the first counts as lost.
		const bool isWithOthers = std::ranges::any_of(std::views::values(mClients), [&](const auto& other) { return !other->IsBot() && other->GetUser() != user; });
		if (isWithOthers && mPartySteps.HasBegun()) {
			if (mGame.GetPlayer(user->get_id())) {
				mGame.OnConnectionLost(user->get_id());
			}
			if (!mGame.GetAbsentPlayer(user->get_id())) {
				Disconnect(client);
				return;
			}
		}

		// A game that ended without a word is still there when its player comes back.
		for (const auto& other : std::vector<std::pair<SystemAddress, ClientPtr>>(mClients.begin(), mClients.end())) {
			if (other.second->GetUser() == user) {
				Disconnect(other.second);
			}
		}

		client->mId = *place;
		mStrangers.erase(client->mSystemAddress);
		if (const auto absent = mGame.GetAbsentPlayer(user->get_id())) {
			WelcomeBack(client, absent);
			return;
		}
		if (!mPartySteps.HasBegun()) {
			mPartySteps.Forget(*place); // This one has chosen no squad yet, whatever an earlier connection did
		}
		client->SetUser(user);
		mClients.insert_or_assign(client->mSystemAddress, client);

		std::cout << "Hello " << client->GetUser()->get_name() << "! " << std::endl;

		// Game state data
		auto& gameStateData = client->GetGameStateData();
		gameStateData.state = static_cast<uint32_t>(GameState::Spaceship);
		gameStateData.type = mGame.GetGameType();

		SendHelloPlayer(client);

		// The client makes its record of another player from this. A hero that comes first crashes it (Darkspin).
		for (const auto& [_, other] : mClients) {
			if (other != client) {
				SendPlayerJoined(client, other->mId);
				SendPlayerJoined(other, client->mId);
			}
		}
		ReachStep(client, Game::PartySteps::Step::Connected);
	}

	bool Server::IsReturning(const ClientPtr& client) const {
		return mReturning.contains(client->mSystemAddress);
	}

	// Past the ship's pages, straight to the level that the others are in.
	void Server::WelcomeBack(const ClientPtr& client, const Game::PlayerPtr& player) {
		Dismiss(player->GetUser()->get_id());
		client->TakeBack(player);
		player->SetStatus(0, 0);
		mReturning.insert_or_assign(client->mSystemAddress, client);
		mSelf->SetTimeoutTime(waitInParty, client->mSystemAddress);
		std::cout << "Welcome back " << client->GetUser()->get_name() << "! " << std::endl;

		auto& gameStateData = client->GetGameStateData();
		gameStateData.state = static_cast<uint32_t>(GameState::Spaceship);
		gameStateData.type = mGame.GetGameType();
		SendHelloPlayer(client);
		for (const auto& [_, other] : mClients) {
			SendPlayerJoined(client, other->mId);
			SendPlayerJoined(other, client->mId);
		}
		// The client takes everybody's squad from these when the party is complete, and prepares their looks while it loads.
		DescribeParty(client);
		SendPartyMergeComplete(client);
	}

	void Server::DescribeParty(const ClientPtr& client) {
		DescribePlayer(client, client->GetPlayer());
		for (const auto& [_, other] : mGame.GetPlayers()) {
			if (other != client->GetPlayer()) {
				DescribePlayer(client, other);
			}
		}
	}

	void Server::DescribePlayer(const ClientPtr& client, const Game::PlayerPtr& player) {
		mGame.SendLabsPlayerUpdate(player); // What the others have not been told yet
		player->Describe();
		SendLabsPlayerUpdate(client, player);
		player->ResetUpdateBits();
	}

	void Server::StartReturning(const ClientPtr& client) {
		client->GetGameStateData().state = static_cast<uint32_t>(GameState::Dungeon);
		SendGameStart(client);
		client->GetPings().Ask(PingQueue::Question::LevelLoaded);
		SendDebugPing(client);
	}

	void Server::Dismiss(int64_t userId) {
		for (const auto& client : std::views::values(std::map(mReturning))) {
			if (client->GetUser()->get_id() == userId) {
				Disconnect(client);
			}
		}
	}

	void Server::OnPlayerStatusUpdate(const ClientPtr& client) {
		const auto& player = client->GetPlayer();
		if (!player) {
			return;
		}

		uint32_t status, oldStatus;
		Read<uint32_t>(mInStream, status);

		float progress, oldProgress;
		Read<float>(mInStream, progress);

		player->GetStatus(oldStatus, oldProgress);
		// The client looks for its step among the bits of the others, who may be further by now (Darkspin).
		player->SetStatus(oldStatus | status, progress);

		std::cout << "OnPlayerStatusUpdate: old(" << oldStatus << ", " << oldProgress << "); new(" << status << ", " << progress << ")" << std::endl;
		switch (status) {
			case 0x02: {
				break;
			}

			case 0x04: {
				// The campaign waits for the player to choose a squad; the tutorial has no such page.
				if (mGame.IsTutorial()) {
					ChooseSquad(client, client->GetUser()->get_account().defaultDeckPveId);
				}
				break;
			}

			case 0x08: {
				if (client->GetGameState() != GameState::PreDungeon) {
					break;
				}
				if (IsReturning(client)) {
					StartReturning(client);
				} else {
					ReachStep(client, Game::PartySteps::Step::LevelLoaded);
				}
				break;
			}

			case 0x20: {
				mGame.LeaveMission(player);
				break;
			}
		}

		if (IsReturning(client)) {
			// It goes on when it sees everybody ready, itself too. The others do not report again, and what it heard of
			// them before the order to load is gone.
			DescribeParty(client);
		}
		mGame.SendLabsPlayerUpdate(player);
	}

	// Whether that can be in a level at all. These come from the game as they are, and may be no numbers.
	static bool IsPlace(const glm::vec3& place) {
		constexpr float farthest = 100000.f; // The largest levels have some hundred
		return std::isfinite(place.x) && std::isfinite(place.y) && std::isfinite(place.z) && std::max({ std::abs(place.x), std::abs(place.y), std::abs(place.z) }) < farthest;
	}

	void Server::OnActionCommandMsgs(const ClientPtr& client) {
		const auto& player = client->GetPlayer();
		if (!player) {
			return;
		}

		ActionCommandData command {};
		Read<ActionCommandCommonData>(mInStream, command.data);

		const auto& object = mGame.GetObjectManager().Get(command.data.objectId);
		if (!object) {
			// Could not find the object.
			return;
		}
		if (object->GetPlayer() != player) {
			mGame.GetLua().Trace(std::format("REFUSED order={} for object={} from player={}", static_cast<int>(command.data.type),
				object->GetId(), player->GetId()));
			return;
		}

		if (!player->GetDeployedCharacterObject()) {
			return; // Back on the ship already
		}

		if (!IsPlace(command.data.position)) {
			mGame.GetLua().Trace(std::format("REFUSED order={} for object={}: no place", static_cast<int>(command.data.type), object->GetId()));
			return;
		}

		// The client moves its hero itself and stamps every command with where the hero is.
		// Between commands the server only times the walk in a straight line, so this corrects it,
		// and shots start from there. Taken for the player's own hero only, and simulated only, so
		// nothing is sent back to move the client's pose.
		// A command sent before the client heard of a teleport still names the old place. It carries the
		// stamp of then too (0x4ded90). Taken at its word, it put a hero back into the teleporter.
		const bool knowsPlace = command.data.inputSyncStamp == object->GetInputSyncStamp();
		if (!knowsPlace) {
			mGame.GetLua().Trace(std::format("OUTDATED object={} command={} stamp={} now={}", object->GetId(),
				static_cast<int>(command.data.type), command.data.inputSyncStamp, object->GetInputSyncStamp()));
		}
		if (knowsPlace && object == player->GetDeployedCharacterObject()) {
			if (const auto& locomotion = object->GetLocomotionData(); locomotion && locomotion->EndPlayerWalk()) {
				mGame.GetLua().Trace(std::format("WALK object={} off={:.1f}", object->GetId(),
					glm::distance(object->GetPosition(), command.data.position)));
			}
			if (Game::Config::GetBool(Game::CONFIG_WATCH_JUMPS)) {
				if (const auto jumps = client->GetJumpWatch().Hear(glm::distance(object->GetPosition(), command.data.position), mGame.GetTime())) {
					utils::TellHost(std::format("{} jumped {} time{}, {:.0f} steps at most", client->GetUser()->get_name(), jumps->jumps, jumps->jumps == 1 ? "" : "s", jumps->farthest));
				}
			}
			object->SetPositionSimulated(command.data.position);
			mGame.SendHeroPlace(object);
		}
#if 0
		std::cout << "------------------------" << std::endl;
		std::cout << "OnActionCommandMsgs(" << static_cast<int>(type) << ", " << bits_to_bytes(mInStream.GetNumberOfUnreadBits()) << ")" << std::endl;
		std::cout << "object: " << std::hex << objectId << std::dec << std::endl;
		std::cout << "unknown: " << std::hex;
		std::cout << static_cast<int>(skipByte[0]);
		for (uint32_t i = 1; i < 3; ++i) {
			std::cout << ", " << static_cast<int>(skipByte[i]);
		}
		std::cout << std::dec << std::endl;
#endif
		mGame.ForgetInteraction(object->GetId()); // Every order replaces a walk to an obelisk
		client->GetPursuitReminder().Stop();
		client->SetInteractionSequence(std::nullopt);
		switch (command.data.type) {
			// Movement
			case ActionCommand::Movement: {
				const auto& locomotionData = object->GetLocomotionData();
				if (!locomotionData) {
					return;
				}

				Read<ActionCommandMovementData>(mInStream, command.movement);
				if (!IsPlace(command.movement.goalPosition)) {
					return;
				}
				if (teleportMovement) {
					command.movement.goalFlags = 0x020;
				}

				// The client names no place while its hero has no body to walk with, as on the first click after
				// a swap, and stands still. Walking on here would put the hero elsewhere for its enemies.
				// Seen in game: mostly exact zeros, sometimes a hair off.
				constexpr float noPlace = 0.1f;
				if (const auto& goal = command.movement.goalPosition; glm::length(goal) < noPlace) {
					mGame.GetLua().Trace(std::format("STAND object={} no place to walk to ({}, {}, {})", object->GetId(), goal.x, goal.y, goal.z));
				} else if (knowsPlace) { // The client ends its walk with a teleport, and stands
					locomotionData->SetGoalPosition(command.movement.goalPosition);
					locomotionData->SetPartialGoalPosition(command.data.position);
					locomotionData->SetGoalFlags(locomotionData->GetGoalFlags() | command.movement.goalFlags);

					mGame.MoveObject(object, *locomotionData, Game::Instance::MoveOrigin::Player);
				}

				// A move ends a held attack, and a request still waiting is answered.
				RejectPendingCast(client);

				// A move order is a new action (the client's move-goal setter 0xa148c0 raises it).
				if (auto events = mGame.GetActionEvents()) {
					events->StartedNewAction(object->GetId());
				}
				break;
			}

			// Stop moving
			case ActionCommand::StopMovement: {
				const auto& locomotionData = object->GetLocomotionData();
				if (!locomotionData) {
					// Object cannot move anyways.
					return;
				}

				Read<ActionCommandMovementData>(mInStream, command.movement);

				// TODO: properly use the data received
				locomotionData->Stop();
				break;
			}

			// Switch hero
			case ActionCommand::SwitchCharacter: {
				Read<uint32_t>(mInStream, command.value);

				// The client asks for no swap it knows is too early, and says so itself.
				if (!player->CanSwap(mGame.GetTime()) || !player->CanBringIn(command.value)) {
					break;
				}
				RejectPendingCast(client);
				player->StartSwapWait(mGame.GetTime());
				mGame.SwitchHero(player, command.value);
				break;
			}

			// Overdrive
			case ActionCommand::Overdrive: {
				if (!mGame.UseOverdrive(player)) {
					SendActionReject(client, command.data.unk[0], command.data.objectId);
					break;
				}
				RejectPendingCast(client);

				// The client looks the id up as an ability, without a null check (0x4d64d0).
				AbilityCommandResponse actionResponse {};
				actionResponse.abilityId = utils::hash_id("Overdrive");
				actionResponse.cooldown = 400; // its script's timetorelease
				actionResponse.timeImmobilized = actionResponse.cooldown;
				SendActionCommandResponse(client, actionResponse, command.data.unk[0]);
				break;
			}

			// Ability
			case ActionCommand::UseCharacterAbility: {
				Read<ActionCommandAbilityData>(mInStream, command.ability);
				if (!IsPlace(command.ability.cursorPosition) || !IsPlace(command.ability.targetPosition)) {
					return;
				}
				client->GetLastCast().Ordered(command.data.unk[0], command.ability.index == 0);
				UseCharacterAbility(client, object, command);
				break;
			}

			// Squad ability
			case ActionCommand::UseSquadAbility: {
				Read<ActionCommandAbilityData>(mInStream, command.ability);
				if (!IsPlace(command.ability.cursorPosition) || !IsPlace(command.ability.targetPosition)) {
					return;
				}
				client->GetLastCast().Ordered(command.data.unk[0], false);
				UseSquadAbility(client, object, command);
				break;
			}

			// Catalyst pickup
			case ActionCommand::CatalystPickup: {
				Read<ActionCommandCatalystData>(mInStream, command.catalyst);

				OrderInteraction(client, command, command.catalyst.objectId);
				break;
			}

			// Sent when the attack button is let go after 0.35 s (0x44d3a0). By then the next swing has often begun, and
			// the client plays it to its end: cut off here, it was seen but hurt nobody.
			case ActionCommand::Cancel: {
				Read<ActionCommandMovementData>(mInStream, command.movement);

				RejectPendingCast(client);
				if (const auto sequence = client->GetLastCast().GetCancelled()) {
					SendActionReject(client, *sequence, command.data.objectId);
					mGame.GetLua().Trace(std::format("CANCEL object={} answered order {}", object->GetId(), *sequence));
				}
				mGame.LetGoOfAttack(player, object);
				break;
			}

			// Interactable
			case ActionCommand::UseInteractableObject: {
				Read<uint32_t>(mInStream, command.value);

				OrderInteraction(client, command, command.value);
				break;
			}

			// Dancing (/dance command)
			case ActionCommand::Dance: {
				// TODO: proper function for dancing
				mGame.SendAnimationState(object, utils::hash_id("emote_dance_all"), false);
				break;
			}

			// Taunting (/taunt command)
			case ActionCommand::Taunt: {
				// TODO: proper function for taunting
				mGame.SendAnimationState(object, utils::hash_id("emote_taunt_all"), false);
				break;
			}

			default:
				break;
		}
#if 0
		PrintDebugStream(mInStream);
		std::cout << "------------------------" << std::endl;
#endif
	}

	// A cast waits this long at most for the hero to be free (Darkspin's ability_basic.go gives a pending repeat
	// its delay plus 2 s; a basic swing is under 1 s).
	constexpr uint64_t PendingCastLifetimeMs = 3000;

	// The ability a hero or squad button stands for. 0 when it has none.
	static uint32_t AbilityOf(const Game::Player& player, const ActionCommandData& command) {
		constexpr uint8_t squad = 0xFF;
		const bool isSquad = command.data.type == ActionCommand::UseSquadAbility;
		return player.GetAbilityId(isSquad ? squad : static_cast<uint8_t>(player.GetCurrentDeckIndex()), static_cast<uint8_t>(command.ability.index));
	}

	void Server::UseCharacterAbility(const ClientPtr& client, const Game::ObjectPtr& object, const ActionCommandData& command, uint64_t expiresAt) {
		const auto& player = client->GetPlayer();

		// Scripts place shots with this, so it has to be where the hero faces now.
		object->SetOrientation(command.data.orientation);

		CombatData combatData {};
		combatData.targetId = command.ability.targetId;
		combatData.cursorPosition = command.ability.cursorPosition;
		combatData.targetPosition = command.ability.targetPosition;
		const uint8_t creatureIndex = static_cast<uint8_t>(player->GetCurrentDeckIndex());
		combatData.abilityId = AbilityOf(*player, command);
		combatData.abilityRank = player->GetAbilityRank(creatureIndex, command.ability.index);
		combatData.unk[0] = command.ability.rank;
		combatData.unk[1] = command.ability.unk;
		combatData.valueFromActionResponse = command.ability.userData;

		// The client dereferences its ability lookup without a null check, so an
		// unknown id in the response crashes it. Ids from the player class are valid.
		std::cout << "UseCharacterAbility id: 0x" << std::hex << combatData.abilityId << std::dec
			<< " index: " << command.ability.index
			<< " hero: " << static_cast<uint32_t>(creatureIndex)
			<< " target: " << command.ability.targetId
			<< " seq: " << static_cast<uint32_t>(command.data.unk[0]) << std::endl;
		const auto index = static_cast<uint8_t>(command.ability.index);
		if (combatData.abilityId == 0 || player->IsAbilityLocked(index) || player->IsSquadAbilityGone(index)) {
			SendActionReject(client, command.data.unk[0], command.data.objectId);
			return;
		}

		if (mGame.PursueBeforeCast(object, combatData)) {
			RejectPendingCast(client);
			OrderPursuit(client, command.data.unk[0], object->GetId());

			// The hero walks to its target first, which is a new action too (0xa149c0).
			if (auto events = mGame.GetActionEvents()) {
				events->StartedNewAction(object->GetId());
			}
			return;
		}

		// The reply carries the cooldown, so the cast is paid for before it goes.
		const auto answer = mGame.PayForCast(object, combatData.abilityId, combatData.abilityRank, 500);
		if (!answer.allowed) {
			AnswerRefusedCast(client, command, answer.readyInMs, expiresAt);
			return;
		}

		// An accepted action replaces a waiting one.
		RejectPendingCast(client);

		AbilityCommandResponse actionResponse {};
		actionResponse.abilityId = combatData.abilityId;
		actionResponse.cooldown = answer.cooldownMs;
		actionResponse.sharedCooldown = object->GetCooldowns().SharedLeft(mGame.GetTime());
		actionResponse.timeImmobilized = answer.holdMs;
		actionResponse.userData = command.ability.userData;
		SendActionCommandResponse(client, actionResponse, command.data.unk[0]);

		const bool scripted = mGame.UseAbility(object, combatData);
		if (!scripted) {
			mGame.GetLua().Trace("NOT-RUN ability=" + std::to_string(combatData.abilityId) + " index=" + std::to_string(command.ability.index));
		}
		if (!scripted && command.ability.index == 0 && !mGame.GetLua().GetAbility(combatData.abilityId)) {
			mGame.WeaponAttack(object, command.ability.targetId, combatData.abilityId, object->GetAttributeData()->GetWeaponDamage());
		}
	}

	void Server::UseSquadAbility(const ClientPtr& client, const Game::ObjectPtr& object, const ActionCommandData& command, uint64_t expiresAt) {
		const auto& player = client->GetPlayer();
		object->SetOrientation(command.data.orientation);

		CombatData combatData {};
		combatData.targetId = command.ability.targetId;
		combatData.cursorPosition = command.ability.cursorPosition;
		combatData.targetPosition = command.ability.targetPosition;
		combatData.abilityId = AbilityOf(*player, command);
		combatData.abilityRank = player->GetAbilityRank(player->GetCurrentDeckIndex(), command.ability.index);
		combatData.unk[0] = command.ability.rank;
		combatData.unk[1] = command.ability.unk;
		combatData.valueFromActionResponse = command.ability.userData;

		std::cout << "Squad ability index: " << static_cast<uint32_t>(command.ability.index)
			<< " ID: 0x" << std::hex << combatData.abilityId << std::dec
			<< " target: " << combatData.targetId << std::endl;

		// See UseCharacterAbility: an unknown id in the response crashes the client.
		const auto index = static_cast<uint8_t>(command.ability.index);
		if (combatData.abilityId == 0 || player->IsAbilityLocked(index) || player->IsSquadAbilityGone(index)) {
			SendActionReject(client, command.data.unk[0], command.data.objectId);
			return;
		}

		const auto answer = mGame.PayForCast(object, combatData.abilityId, combatData.abilityRank, 2000);
		if (!answer.allowed) {
			AnswerRefusedCast(client, command, answer.readyInMs, expiresAt);
			return;
		}
		RejectPendingCast(client);
		mGame.UseAbility(object, combatData);

		AbilityCommandResponse actionResponse {};
		actionResponse.abilityId = combatData.abilityId;
		actionResponse.cooldown = answer.cooldownMs;
		actionResponse.sharedCooldown = object->GetCooldowns().SharedLeft(mGame.GetTime());
		actionResponse.timeImmobilized = answer.holdMs;
		actionResponse.userData = command.ability.userData;
		SendActionCommandResponse(client, actionResponse, command.data.unk[0]);
	}

	void Server::AnswerRefusedCast(const ClientPtr& client, const ActionCommandData& command, std::optional<uint32_t> readyInMs, uint64_t expiresAt) {
		// The client sends an ability up to a second early (0x4df1f0), and the original has it wait then (0x9e0660).
		constexpr uint32_t longestWaitMs = 1000;

		// A held basic attack asks again before its swing ends; answered "accepted, ends now", the client pulled
		// the arm back and swung twice. It waits however long that is, as Darkspin's pending basic does.
		const bool isBasicAttack = command.data.type == ActionCommand::UseCharacterAbility && command.ability.index == 0;
		if (!readyInMs || (!isBasicAttack && *readyInMs > longestWaitMs)) {
			// This leaves an older one waiting.
			SendActionReject(client, command.data.unk[0], command.data.objectId);
			return;
		}
		RejectPendingCast(client);
		client->SetPendingCast(PendingCast { command, expiresAt ? expiresAt : mGame.GetTime() + PendingCastLifetimeMs });
	}

	static std::string_view ToString(Game::Interaction::State state) {
		using State = Game::Interaction::State;
		switch (state) {
			case State::Refused: return "refused";
			case State::Walking: return "walks there";
			case State::Using: return "uses it";
		}
		return "?";
	}

	void Server::OrderInteraction(const ClientPtr& client, const ActionCommandData& command, uint32_t objectId) {
		const auto interaction = mGame.WalkToInteract(client->GetPlayer(), objectId);
		mGame.GetLua().Trace(std::format("USE object={} by={} answer={}", objectId, command.data.objectId, ToString(interaction.state)));
		AnswerInteraction(client, command.data.unk[0], command.data.objectId, interaction);
	}

	void Server::AnswerInteraction(const ClientPtr& client, uint8_t sequence, uint32_t heroId, const Game::Interaction& interaction) {
		using State = Game::Interaction::State;

		// The client holds the hero still until it is answered: unanswered, it stood for seconds after each item.
		switch (interaction.state) {
			case State::Refused:
				SendActionReject(client, sequence, heroId);
				break;

			case State::Walking:
				RejectPendingCast(client);
				client->SetInteractionSequence(sequence);
				OrderPursuit(client, sequence, heroId);
				break;

			case State::Using: {
				RejectPendingCast(client);
				AbilityCommandResponse answer {};
				answer.abilityId = interaction.abilityId;
				answer.timeImmobilized = interaction.holdMs;
				answer.cooldown = interaction.holdMs;
				answer.userData = 0xFFFFFFFF;
				SendActionCommandResponse(client, answer, sequence);
				break;
			}
		}
	}

	void Server::EndInteractionWalk(const Game::Player& player, uint32_t heroId, const Game::Interaction& interaction) {
		const auto& client = GetClient(player.GetId());
		const auto sequence = client ? client->TakeInteractionSequence() : std::nullopt;
		if (!sequence) {
			return;
		}
		client->GetPursuitReminder().Stop();
		AnswerInteraction(client, *sequence, heroId, interaction);
	}

	void Server::RejectPendingCast(const ClientPtr& client) {
		const auto& pending = client->GetPendingCast();
		if (!pending) {
			return;
		}
		// The client still holds that request's prediction, so it is answered, not dropped.
		SendActionReject(client, pending->command.data.unk[0], pending->command.data.objectId);
		client->SetPendingCast(std::nullopt);
	}

	void Server::UpdatePendingCasts() {
		for (const auto& [_, client] : mClients) {
			const auto& pending = client->GetPendingCast();
			if (!pending) {
				continue;
			}

			const auto& player = client->GetPlayer();
			const auto object = player ? player->GetDeployedCharacterObject() : nullptr;
			if (!object || object->GetId() != pending->command.data.objectId || object->GetHealth() <= 0 ||
				mGame.GetTime() >= pending->expiresAt) {
				RejectPendingCast(client);
				continue;
			}

			if (!mGame.IsCastReady(object, AbilityOf(*player, pending->command), pending->command.ability.rank)) {
				continue;
			}

			// A retry that is refused again keeps the first request's expiry.
			const auto [command, expiresAt] = *pending;
			client->SetPendingCast(std::nullopt);
			if (command.data.type == ActionCommand::UseSquadAbility) {
				UseSquadAbility(client, object, command, expiresAt);
			} else {
				UseCharacterAbility(client, object, command, expiresAt);
			}
		}
	}

	void Server::OrderPursuit(const ClientPtr& client, uint8_t sequence, uint32_t objectId) {
		SendActionPursuit(client, sequence, objectId);
		client->GetPursuitReminder().Start({ sequence, objectId }, mGame.GetTime());
	}

	void Server::UpdatePursuitReminders() {
		for (const auto& [_, client] : mClients) {
			if (const auto answer = client->GetPursuitReminder().TakeDue(mGame.GetTime())) {
				SendActionPursuit(client, answer->sequence, answer->objectId);
			}
		}
	}

	void Server::OnChainPlayerMsgs(const ClientPtr& client) {
		// What the player chose on the ship's planet screen, before a mission or after one.
		enum Choice : uint8_t { AskForPlanet = 0, Deploy = 1, CashOut = 2, AskForRewards = 4 };

		uint8_t choice;
		Read<uint8_t>(mInStream, choice);
		std::cout << "OnChainPlayerMsgs: " << static_cast<int>(choice) << std::endl;

		switch (choice) {
			case AskForPlanet:
				SendChainVoteMessages(client, 0);
				SendChainVoteMessages(client, 1);
				break;

			case Deploy: {
				uint8_t unknown;
				Read<uint8_t>(mInStream, unknown);

				uint32_t squadId;
				Read<uint32_t>(mInStream, squadId);

				ChooseSquad(client, squadId);
				break;
			}

			case CashOut:
				SendChainVoteMessages(client, 2);
				break;

			case AskForRewards:
				mGame.CollectRewards(client->GetPlayer());
				SendChainCashOutMessages(client);
				break;
		}
	}

	void Server::OnCrystalDragMessage(const ClientPtr& client) {
		const auto& player = client->GetPlayer();
		if (!player) {
			return;
		}

		uint32_t crystalSlot;
		Read<uint32_t>(mInStream, crystalSlot);

		uint32_t moveType;
		Read<uint32_t>(mInStream, moveType);

		uint32_t pickupTime;
		Read<uint32_t>(mInStream, pickupTime);

		uint32_t dropTime;
		Read<uint32_t>(mInStream, dropTime);

		uint32_t unk;
		Read<uint32_t>(mInStream, unk);

		uint32_t newSlot;
		Read<uint32_t>(mInStream, newSlot);

		const auto& creature = player->GetDeployedCharacterObject();
		if (!creature) {
			SendCrystalMessage(client, 3, crystalSlot, 0, Game::Catalyst());
			return;
		}

		const auto& catalyst = player->GetCatalyst(crystalSlot);
		if (!catalyst) {
			SendCrystalMessage(client, 3, crystalSlot, 0, Game::Catalyst());
			return;
		}

		switch (moveType) {
			// Move catalyst out of grid into the world (dropping it on the ground)
			case 0: {
				mGame.GetRewardDrops().PutDownCrystal(*player, crystalSlot);
				SendCrystalMessage(client, 2, crystalSlot, 0xFFFFFFFF, Game::Catalyst());
				break;
			}

			case 1: {
				SendCrystalMessage(client, 2, crystalSlot, newSlot, Game::Catalyst());
				break;
			}

			// Move catalyst inside the grid
			case 2: {
				if (!player->IsCatalystSlotOpen(newSlot)) {
					SendCrystalMessage(client, 3, crystalSlot, 0, Game::Catalyst());
					break;
				}
				if (crystalSlot != newSlot) {
					const auto& otherCatalyst = player->GetCatalyst(newSlot);
					player->SetCatalyst(catalyst, newSlot);
					player->SetCatalyst(otherCatalyst, crystalSlot);
					mGame.GetCrystalEffects().Refresh(*player);
				}
				SendCrystalMessage(client, 2, crystalSlot, newSlot, catalyst);
				break;
			}

			default: {
				SendCrystalMessage(client, 0, 0, 0, Game::Catalyst());
				break;
			}
		}
	}

	void Server::OnLootDropMessage(const ClientPtr& client) {
		const auto& player = client->GetPlayer();
		if (!player) {
			return;
		}
		/*
		uint32_t crystalSlot;
		Read<uint32_t>(mInStream, crystalSlot);

		uint32_t moveType;
		Read<uint32_t>(mInStream, moveType);

		uint32_t pickupTime;
		Read<uint32_t>(mInStream, pickupTime);

		uint32_t dropTime;
		Read<uint32_t>(mInStream, dropTime);

		uint32_t unk;
		Read<uint32_t>(mInStream, unk);

		uint32_t newSlot;
		Read<uint32_t>(mInStream, newSlot);
		*/

		if (mLogsPackets) {
			std::cout << "-- LootDropMessage --" << std::endl;
			PrintDebugStream(mInStream);
			std::cout << std::endl << "------------------------" << std::endl;
		}

		// 0x2, 0x0, 0x0, 0x0, 0x0, 0x0, 0x0, 0x0, 0x20, 0x41, 0xbd, 0x17, 0x90, 0x42, 0xbd, 0x17, 0xc4, 0xa, 0xa2, 0x17, 0xc8, 0x1a, 0xc8, 0x11
		// 0xc0, 0x26, 0x89, 0x18, 0x30, 0x28, 0x89, 0x18, 0xc4, 0xa, 0xa2, 0x17

		// SendCrystalMessage(client, crystalData);
		/*
		constexpr MessageID LootDataUpdate = 0x9A;
		constexpr MessageID ServerEvent = 0x9B;
		constexpr MessageID ActionCommandMsgs = 0x9C;
		constexpr MessageID PlayerDamage = 0x9E;
		constexpr MessageID LootSpawned = 0x9F;
		constexpr MessageID LootAcquired = 0xA0;
		*/
	}
	
	void Server::OnDebugPing(const ClientPtr& client) {
		const auto& player = client->GetPlayer();
		if (!player) {
			return;
		}

		uint64_t time;
		Read<uint64_t>(mInStream, time);


#ifdef _WIN32
		std::string timeString(0x20, '\0');
		if (const auto* timePtr = _gmtime64(reinterpret_cast<const __time64_t*>(&time))) {
			strftime(&timeString[0], 0x20, "%H:%M:%S", timePtr);
		} else {
			timeString = std::to_string(time);
		}

		std::cout << "-- DebugPing --" << std::endl;
		std::cout << timeString << ", 0x" << std::hex << time << std::dec << std::endl;
		std::cout << "---------------" << std::endl;
#endif
		

		// Schedule other packets?
		switch (client->GetGameState()) {
			case GameState::Spaceship: {
				auto& gameStateData = client->GetGameStateData();
				if (IsReturning(client)) {
					// It has read who is in the party. The squad was chosen before, so it can load the level.
					gameStateData.state = static_cast<uint32_t>(GameState::PreDungeon);
					SendGamePrepareForStart(client);
					break;
				}
				gameStateData.state = static_cast<uint32_t>(GameState::ChainVoting);

				// SendChainGame(client, 0);
				break;
			}

			case GameState::ChainVoting: {
				SendChainVoteMessages(client, 0);
				break;
			}

			case GameState::ChainCashOut: {
				SendChainCashOutMessages(client);
				break;
			}

			case GameState::PreDungeon: {
				break;
			}

			case GameState::Dungeon: {
				if (client->GetPings().TakeAnswer() != PingQueue::Question::LevelLoaded) {
					break;
				}

				if (IsReturning(client)) {
					mReturning.erase(client->mSystemAddress);
					mClients.insert_or_assign(client->mSystemAddress, client);
					SendQuickGame(client);
					mGame.BringBack(client);
					SetPatience();
				} else {
					ReachStep(client, Game::PartySteps::Step::InLevel);
				}
				break;
			}
		}
	}

	void Server::ChooseSquad(const ClientPtr& client, uint32_t squadId) {
		// Before the first level, and for the next one once a level is won. Not in the middle of one.
		const auto& player = client->GetPlayer();
		const bool isWon = mGame.GetChainData().GetResult().has_value();
		if (!player || IsReturning(client) || (isWon ? !mGame.GetMissionEnd().CanFlyOn(*player) : mGame.IsUnderWay())) {
			return;
		}
		const auto& user = client->GetUser();
		if (!user) {
			return;
		}
		auto lock = user->Lock();
		const auto squad = user->GetSquadById(squadId) ? user->GetPlayableSquad(squadId) : nullptr;
		lock.unlock(); // The next step may need the accounts of all
		if (!squad) {
			std::cout << "Could not prepare the game: no squad " << squadId << std::endl;
			return;
		}
		client->mSquadId = squad->GetId();
		ReachStep(client, Game::PartySteps::Step::SquadChosen);
	}

	void Server::ReachStep(const ClientPtr& client, Game::PartySteps::Step step) {
		if (mPartySteps.Reach(step, client->GetId(), utils::get_milliseconds())) {
			TakeSteps();
		} else {
			mGame.GetLua().Trace(std::format("STEP {} of player={} is not awaited", static_cast<int>(step), client->GetId()));
		}
	}

	uint8_t Server::GetPeople() const {
		uint8_t places = 0;
		for (const auto& [_, client] : mClients) {
			if (!client->IsBot()) {
				places |= 1 << client->GetId();
			}
		}
		return places;
	}

	void Server::SeatBots() {
		const auto& roster = mGame.GetRoster();
		if (mPartySteps.HasBegun()) {
			return;
		}
		for (const auto userId : roster.GetUsers()) {
			const auto place = roster.GetPlace(userId);
			const auto skill = Game::BotAccounts::Instance().GetSkill(userId);
			if (!place || !skill || mGame.GetPlayer(userId)) {
				continue;
			}
			// No connection has such an address, and it comes after those of the people.
			SystemAddress address;
			address.binaryAddress = 0xFFFFFFFF;
			address.port = *place;
			const auto client = std::make_shared<Client>(*this, address);
			client->mId = *place;
			client->SetUser(SporeNet::Get().GetUserManager().GetUserById(userId));
			client->GetGameStateData().state = static_cast<uint32_t>(GameState::Spaceship);
			client->GetGameStateData().type = mGame.GetGameType();
			mGame.SetBot(client->GetPlayer(), *skill);
			for (const auto& [_, other] : mClients) {
				SendPlayerJoined(other, client->mId);
			}
			mClients.insert_or_assign(address, client);
		}
	}

	void Server::LetBotsFollow() {
		using Step = Game::PartySteps::Step;
		const auto people = GetPeople();
		for (const auto step : { Step::Connected, Step::SquadChosen, Step::LevelLoaded, Step::InLevel }) {
			if (!mPartySteps.HasAnyReached(step, people)) {
				continue;
			}
			for (const auto& client : std::views::values(std::map(mClients))) {
				if (!client->IsBot() || mPartySteps.HasAnyReached(step, 1 << client->GetId())) {
					continue;
				}
				if (step == Step::SquadChosen) {
					if (!mGame.GetArena()) {
						Game::BotAccounts::Instance().ChooseHeroes(*client->GetUser(), mGame.GetChainData().GetKnownEnemies());
					}
					ChooseSquad(client, client->GetUser()->get_account().defaultDeckPveId);
				} else {
					ReachStep(client, step);
				}
			}
		}
	}

	void Server::TakeSteps() {
		using Step = Game::PartySteps::Step;
		const auto now = utils::get_milliseconds();
		const auto places = mGame.GetRoster().GetPlaces();
		const bool isComplete = !mGame.GetRoster().IsOpen() || std::popcount(places) >= static_cast<int>(Game::Config::GetU32(Game::CONFIG_TEST_PARTY_SIZE));
		if (isComplete && mPartySteps.TakeComplete(Step::Connected, places, now)) {
			MergeParty();
		}
		if (mPartySteps.TakeComplete(Step::SquadChosen, places, now)) {
			PrepareLevel();
		}
		if (mPartySteps.TakeComplete(Step::LevelLoaded, places, now)) {
			StartLevel();
		}
		if (mPartySteps.TakeComplete(Step::InLevel, places, now)) {
			EnterLevel();
		}
	}

	void Server::LeaveLateBehind() {
		using Step = Game::PartySteps::Step;
		auto& roster = mGame.GetRoster();
		if (roster.IsOpen()) {
			return; // Friends may take their time to come
		}
		const auto now = utils::get_milliseconds();
		const auto places = roster.GetPlaces();
		uint8_t late = 0;
		for (const auto step : { Step::Connected, Step::SquadChosen, Step::LevelLoaded, Step::InLevel }) {
			late |= mPartySteps.GetLate(step, places, now);
			if (const auto seconds = mPartySteps.TakeWarning(step, places, now)) {
				const auto missing = mPartySteps.GetMissing(step, places);
				for (const auto userId : roster.GetUsers()) {
					if (const auto place = roster.GetPlace(userId); place && missing & 1 << *place) {
						mGame.Say(userId, std::format("The others are ready. They go on without you in {} seconds.", *seconds));
					}
				}
			}
		}
		if (late == 0) {
			return;
		}
		for (const auto userId : roster.GetUsers()) {
			const auto place = roster.GetPlace(userId);
			if (!place || !(late & 1 << *place)) {
				continue;
			}
			mGame.GetLua().Trace(std::format("LATE player={}", *place));
			// What they won is theirs. Does nothing when no mission is won, or they have it already.
			mGame.CollectRewards(mGame.GetPlayer(userId));
			roster.Leave(userId);
			Blaze::GameManagerComponent::TellPlayerRemoved(roster.GetUsers(), mGame.GetId(), userId, Blaze::PlayerRemovedReason::PlayerJoinTimeout);
			Blaze::GameManagerComponent::SendHome(userId, mGame.GetId());
			mGame.OnPlayerLeft(userId);
		}
	}

	void Server::SendEverybodyHome() {
		mIsOver = true;
		const auto& roster = mGame.GetRoster();
		for (const auto userId : roster.GetUsers()) {
			if (!roster.IsBot(userId)) {
				Blaze::GameManagerComponent::SendHome(userId, mGame.GetId());
			}
		}
	}

	void Server::MergeParty() {
		mGame.GetRoster().Close();
		SetPatience();
		if (const auto* arena = mGame.GetArena()) {
			// The lobby draws three heroes of everybody and crashes without them (0x4035BA). What they pick there comes after.
			const auto hasHeroes = [](const auto& client) {
				const auto lock = client->GetUser()->Lock();
				return client->GetUser()->GetPlayableSquad(client->GetUser()->get_account().defaultDeckPveId) != nullptr;
			};
			// A team may have gone before the lobby, too.
			if (arena->GetScore().GetWinner() || !std::ranges::all_of(std::views::values(mClients), hasHeroes)) {
				SendEverybodyHome();
				return;
			}
			TellSquads();
		}
		if (mGame.IsTutorial()) {
			// The client takes the squads when the party is complete, and builds their looks while it loads. A new player has been
			// on no ship that built them before: told later, the hero stood in the level without a body for as long as that takes.
			TellSquads();
			for (const auto& player : std::views::values(mGame.GetPlayers())) {
				mGame.SendLabsPlayerUpdate(player);
			}
		}
		if (mClients.size() > 1) {
			// What was sent before the last of them came, that one has missed.
			for (const auto& [_, player] : mGame.GetPlayers()) {
				player->Introduce();
				mGame.SendLabsPlayerUpdate(player);
			}
		}
		for (const auto& [_, client] : mClients) {
			SendPartyMergeComplete(client);
		}
		if (mGame.GetArena()) {
			SendToArenaLobby();
		}
	}

	void Server::TellSquads() {
		for (const auto& client : std::views::values(mClients)) {
			const auto& user = client->GetUser();
			const auto lock = user->Lock();
			client->GetPlayer()->SetSquad(user->GetPlayableSquad(user->get_account().defaultDeckPveId));
		}
	}

	void Server::SetPatience() {
		const auto patience = std::popcount(GetPeople()) > 1 ? waitInParty : waitForEver;
		for (const auto& [address, _] : mClients) {
			mSelf->SetTimeoutTime(patience, address);
		}
	}

	void Server::PrepareLevel() {
		if (mGame.GetChainData().GetResult()) {
			mGame.FlyOn();
		}
		for (const auto& [_, client] : mClients) {
			const auto& user = client->GetUser();
			const auto lock = user->Lock();
			client->GetGameStateData().state = static_cast<uint32_t>(GameState::PreDungeon);
			if (mGame.IsTutorial()) {
				continue; // It has its squad (MergeParty). Without a page for it, its client has reported 4 already, does not say so again, and waits to see it
			}
			client->GetPlayer()->SetSquad(user->GetSquadById(client->mSquadId));
			// A new level, so what they said of the one before is gone. The clients wait until all have loaded, and a bot has
			// nothing to load.
			constexpr uint32_t loading = 0x02, loaded = 0x04, ready = 0x08;
			client->GetPlayer()->SetStatus(client->IsBot() ? loading | loaded | ready : 0, client->IsBot() ? 1.f : 0.f);
		}
		for (const auto& [_, client] : mClients) {
			SendGamePrepareForStart(client);
		}
	}

	void Server::StartLevel() {
		for (const auto& [_, client] : mClients) {
			auto& gameStateData = client->GetGameStateData();
			gameStateData.state = static_cast<uint32_t>(GameState::Dungeon);
			gameStateData.type = mGame.GetGameType();

			if (mGame.GetArena()) {
				// The client takes it only while it is still loading
				SendArena(client, PacketID::ArenaGameMsgs, ArenaMessages::Countdown(mGame.GetArena()->GetCountdownSeconds()));
			}
			SendGameStart(client);
			client->GetPings().Ask(PingQueue::Question::LevelLoaded);
			SendDebugPing(client);
		}
	}

	void Server::EnterLevel() {
		cAIDirector director;
		director.mBossId = 0;
		director.mbBossSpawned = false;
		for (const auto& [_, client] : mClients) {
			SendDirectorState(client, director);
			SendQuickGame(client);
		}

		mGame.OnPartyStart();
		if (mGame.GetArena()) {
			for (const auto& [_, player] : mGame.GetPlayers()) {
				mGame.SwapCharacter(player, player->IsHeroOpen(1) ? 1 : 0);
			}
		}
	}

	void Server::OnPlayerLeft(const Game::PlayerPtr& player) {
		for (const auto& [_, client] : mReturning) {
			SendPlayerDeparted(client, player->GetId());
		}
		for (const auto& client : std::views::values(std::map(mClients))) {
			if (client->GetPlayer() == player) {
				Disconnect(client);
			} else {
				SendPlayerDeparted(client, player->GetId());
			}
		}
		SetPatience();
		mPartySteps.Forget(player->GetId());
		if (const auto* arena = mGame.GetArena(); arena && arena->GetScore().GetWinner() && !mClients.empty() &&
			std::ranges::all_of(std::views::values(mClients), [](const auto& client) { return client->GetGameState() == GameState::ArenaLobby; })) {
			// Nobody is left to play against. The way from the lobby to the results is closed in the client.
			SendEverybodyHome();
			return;
		}
		TakeSteps();
	}

	void Server::SendHelloPlayer(const ClientPtr& client) {
		// Packet size: 0x08
		const auto& guid = mSelf->GetGuidFromSystemAddress(UNASSIGNED_SYSTEM_ADDRESS);

		auto addr = mSelf->GetSystemAddressFromGuid(guid);
		/*
		if (1) { // add check for local
			addr = SystemAddress("127.0.0.1", addr.port);
		}
		*/

		/*
			u8: type
			u8: gameIndex (player id in game)
			u32: ip
			u16: port
		*/

		// uint8_t type = static_cast<uint8_t>(Blaze::GameType::Tutorial);

		// Does this value determine if you are the host?
		uint8_t type = 0; // This makes darkspore log "I AM PLAYER client->mId" internally
		
		BitStream outStream(8);
		outStream.Write(PacketID::HelloPlayer);
		outStream.Write<uint8_t>(type);
		outStream.Write<uint8_t>(client->mId);
		outStream.WriteBits(reinterpret_cast<const uint8_t*>(&addr.binaryAddress), sizeof(addr.binaryAddress) * 8, true);
		outStream.Write(addr.port);

		Send(outStream, client);
	}

	void Server::SendReconnectPlayer(const ClientPtr& client, GameState gameState) {
		if (client->SetGameState(gameState)) {
			BitStream outStream(8);
			outStream.Write(PacketID::ReconnectPlayer);

			Write<uint32_t>(outStream, static_cast<uint32_t>(gameState));

			Send(outStream, client);
		}
	}

	void Server::SendConnected(const ClientPtr& client) {
		// TODO: verify incoming connection

		BitStream outStream(8);
		outStream.Write(PacketID::Connected);

		Send(outStream, client);
	}

	void Server::SendPlayerJoined(const ClientPtr& client, uint8_t place) {
		// Packet size: 0x01
		BitStream outStream(8);
		outStream.Write(PacketID::PlayerJoined);
		outStream.Write<uint8_t>(place);

		Send(outStream, client);
	}

	void Server::SendPlayerDeparted(const ClientPtr& client, uint8_t place) {
		// Packet size: 0x01
		BitStream outStream(8);
		outStream.Write(PacketID::PlayerDeparted);
		outStream.Write<uint8_t>(place);

		Send(outStream, client);
	}

	void Server::SendPlayerStatusUpdate(const ClientPtr& client, uint8_t playerState) {
		BitStream outStream(8);
		outStream.Write(PacketID::PlayerStatusUpdate);
		outStream.Write<uint8_t>(playerState);

		Send(outStream, client);
	}

	void Server::SendGameState(const ClientPtr& client, const GameStateData& data) {
		// data in here seems to only be used in spectator, dungeon, cinematic, tutorial and some other state

		// arg0 and arg1 is moved to other values in sub_9D79C0

		BitStream outStream(8);
		outStream.Write(PacketID::GameState);

		// Game time
		Write<uint64_t>(outStream, mGame.GetTime());
		// sub_9D79C0 sets these 2 values to +38h and +3Ch

		// Game objective completion time
		Write<uint64_t>(outStream, mGame.GetTimeElapsed());
		Write<uint8_t>(outStream, static_cast<uint8_t>(data.state)); // mov [simulator+18h], value2 (default: 0) is this a boolean?
		
		// Game type
		Write<uint32_t>(outStream, static_cast<uint32_t>(data.type));

		// sub_9C16D0 - unused?
		Write<uint32_t>(outStream, 1);			// mov [simulator+3B41Ch], value (default: 0)

		Send(outStream, client);
	}

	void Server::SendGameState() {
		// data in here seems to only be used in spectator, dungeon, cinematic, tutorial and some other state

		// arg0 and arg1 is moved to other values in sub_9D79C0

		// Packet size: 0x19
		BitStream outStream(8);
		outStream.Write(PacketID::GameState);

		// sub_9D7830
		// this is probably double
		Write<double>(outStream, 0.0);
		// Write<uint32_t>(outStream, data.var0);		// mov [eax+30h], value0, an address? used in sub_9D7A70
		// Write<uint32_t>(outStream, data.var1);	// mov [eax+34h], value1, an address?, cmp'd against
		// sub_9D79C0 sets these 2 values to +38h and +3Ch

		// sub_9C1B30(GET), sub_9C1B50(SET) - game objective completion time
		Write<uint64_t>(outStream, mGame.GetTimeElapsed());

		Write<uint8_t>(outStream, static_cast<uint8_t>(GameState::Dungeon)); // mov [simulator+18h], value2 (default: 0)

		// sub_9C16F0
		Write<uint32_t>(outStream, static_cast<uint32_t>(mGame.GetGameType()));		// mov [simulator+3B420h], value (default: 0xFFFFFFFF)

		// sub_9C16D0 - unused?
		Write<uint32_t>(outStream, 1);			// mov [simulator+3B41Ch], value (default: 0)

		SendBroadcast(outStream);
	}

	void Server::SendLabsPlayerUpdate(const ClientPtr& client, const Game::PlayerPtr& player) {
		if (!player) {
			return;
		}

		uint16_t updateBits = player->GetUpdateBits();
		if (updateBits == 0) {
			return;
		}

		BitStream outStream(8);
		outStream.Write(PacketID::LabsPlayerUpdate);

		Write<uint8_t>(outStream, player->GetId());
		Write<uint16_t>(outStream, updateBits);

		// write player
		if (updateBits & labsPlayerBits::PlayerBits) {
			player->WriteReflection(outStream);
		}

		// write characters
		if (updateBits & labsPlayerBits::CharacterMask) {
			for (uint32_t i = 0; i < 3; ++i) {
				if (updateBits & (labsPlayerBits::CharacterBits << i)) {
					player->GetCharacter(i).WriteReflection(outStream);
				}
			}
		}

		// write crystals
		if (updateBits & labsPlayerBits::CrystalMask) {
			for (uint32_t i = 0; i < 9; ++i) {
				if (updateBits & (labsPlayerBits::CrystalBits << i)) {
					player->GetCatalyst(i).WriteReflection(outStream);
				}
			}
		}

		Send(outStream, client);
	}

	void Server::SendDirectorState(const ClientPtr& client, const cAIDirector& director) {
		BitStream outStream(8);
		outStream.Write(PacketID::DirectorState);

		director.WriteReflection(outStream);

		Send(outStream, client);
	}

	void Server::SendPlayerCharacterDeploy(const ClientPtr& client, const Game::PlayerPtr& player, uint32_t creatureIndex) {
		if (!player) {
			return;
		}

		const auto& characterObject = player->GetCharacterObject(creatureIndex);
		if (!characterObject) {
			return;
		}

		// Packet size: 0x09
		BitStream outStream(8);
		outStream.Write(PacketID::PlayerCharacterDeploy);

		Write<uint8_t>(outStream, player->GetId());
		Write<uint32_t>(outStream, creatureIndex);
		Write<uint32_t>(outStream, characterObject->GetId()); // tObjID, object id

		Send(outStream, client);
	}

	void Server::SendObjectCreate(const ClientPtr& client, const Game::ObjectPtr& object, Game::Extent extent) {
		if (!object) {
			return;
		}

		const auto turns = glm::degrees(glm::eulerAngles(object->GetOrientation()));

		// Packet data
		BitStream outStream(8);
		outStream.Write(PacketID::ObjectCreate);

		// set object id to 1?
		Write<uint32_t>(outStream, object->GetId());

		// object creation data
		cGameObjectCreateData createData;
		createData.noun = Game::NewItems::NounFor(client ? client->GetUser().get() : nullptr, object->GetNounId());
		createData.position = extent == Game::Extent::Everything ? object->GetRestingPosition() : object->GetPosition();
		createData.rotXDegrees = turns.x;
		createData.rotYDegrees = turns.y;
		createData.rotZDegrees = turns.z;
		createData.assetId = object->GetAssetId();
		// The size it is made with; what it has grown since is in the object itself (see Newcomers).
		createData.scale = object->GetMarkerScale();
		createData.team = object->GetTeam();
		createData.hasCollision = object->HasCollision();
		createData.playerControlled = object->IsPlayerControlled();

		// write reflection of creation and the object
		createData.WriteReflection(outStream);
		object->WriteReflection(outStream, extent);

		// write update data (same as in ObjectUpdate
		// is the u8 value here "team"?
#if 1
		/*
		Write<uint8_t>(outStream, 0x00);
		Write<uint32_t>(outStream, createData.noun);

		// at u8 (0x19) this makes it crash because it assumes a memory address in the client
		Write<uint32_t>(outStream, 0x00);

		// position?
		Write(outStream, createData.position);
		*/
#else
		for (uint8_t id = 0; id <= 0; ++id) {
			Write<uint8_t>(outStream, id);
			Write<uint32_t>(outStream, createData.noun);
			Write<uint32_t>(outStream, 0x00);

			// position?
			createData.position.WriteTo(outStream);
		}
#endif
		Send(outStream, client);
	}

	void Server::SendObjectUpdate(const ClientPtr& client, const Game::ObjectPtr& object) {
		if (!object) {
			return;
		}

		// Packet data
		BitStream outStream(8);
		outStream.Write(PacketID::ObjectUpdate);

		Write<uint32_t>(outStream, object->GetId());
		object->WriteReflection(outStream);

		// 0x15 data in loop

		Send(outStream, client);
	}

	void Server::SendObjectDelete(const ClientPtr& client, const Game::ObjectPtr& object) {
		// 100%
		if (!object) {
			return;
		}

		BitStream outStream(8);
		outStream.Write(PacketID::ObjectDelete);

		Write<uint32_t>(outStream, object->GetId());

		Send(outStream, client);
	}

	void Server::SendObjectDelete(const ClientPtr& client, const std::vector<Game::ObjectPtr>& objects) {
		// 100%
		if (objects.empty()) {
			return;
		}

		BitStream outStream(8);
		outStream.Write(PacketID::ObjectDelete);
		for (auto object : objects) {
			if (object) {
				Write<uint32_t>(outStream, object->GetId());
			}
		}

		Send(outStream, client);
	}

	void Server::SendActionCancel(const ClientPtr& client, uint8_t value, uint32_t otherValue) {
		BitStream outStream(0x38 + 1);
		outStream.Write(PacketID::ActionCommandResponse);

		Write<uint8_t>(outStream, value);
		Write<uint8_t>(outStream, 0x02); // Action type:  Cancel
		
		outStream.SetWriteOffset(bits_to_bytes(0x34 + 1));
		Write<uint32_t>(outStream, otherValue);

		Send(outStream, client);
	}

	void Server::SendActionCommandResponse(const ClientPtr& client, uint8_t type) {
		BitStream outStream(8);
		outStream.Write(PacketID::ActionCommandResponse);

		// seems like bitflags but only one is accepted at a time.
		Write<uint8_t>(outStream, 0xFF);
		Write<uint8_t>(outStream, type);
		Write<uint8_t>(outStream, 0xAA);
		Write<uint8_t>(outStream, 0xBB);

		// WriteDebugData(outStream, 0x34);

		switch (type) {
			// ability data?
			case 0x01: {
				/*
				byte 0 = arg_0 -> sub_4E21D0 | esi+1Ch | 
				byte 1 = unk
				byte 2 = unk
				byte 3 = unk
				*/

				/*
					Sage abilities
						SupportHealerBasic
						TreeOfLife
						CastEnrage
						SupportHealerSupport
						SupportHealerPassiveModifier
				*/

				Write<uint32_t>(outStream, utils::hash_id("TreeOfLife")); // arg_0 -> sub_9DFB40 (must be a valid object)
				Write<uint32_t>(outStream, 1); // compared to 0
				Write<uint32_t>(outStream, 0);

				auto time = mGame.GetTimeElapsed();
				Write<uint64_t>(outStream, time + 1000); // arg_0 -> sub_9D7A00 (packed as 64 bit)
				Write<uint64_t>(outStream, time + 2000); // arg_0 -> sub_9D7A00_2 (packed as 64 bit)
				Write<uint64_t>(outStream, time + 3000); // arg_0 -> sub_9D7A00_3 (packed as 64 bit)
				Write<uint64_t>(outStream, time + 4000); // arg_0 -> sub_9D7A00_4 (packed as 64 bit)

				Write<uint32_t>(outStream, 0);
				Write<uint32_t>(outStream, 0x123456); // arg_4 -> sub_4E21D0 (sets dword_143FE3C)
				break;
			}

			case 0x02: {
				/*
					if byte_143FD6E == stream[1] {
						byte_143FD6C = 0;
					}

					if byte_143FDE2 == stream[1] {
						byte_143FDE0 = 0;
					}
				*/
				WriteDebugData(outStream, 0x30);
				Write<uint32_t>(outStream, 0x11112222); // dword_143FE3C
				break;
			}

			case 0x04: {
				break;
			}

			case 0x08: {
				// move to position with or without stopping distance
				WriteDebugData(outStream, 0x34);
				break;
			}

			case 0x10:
				// reset value sent to 0x02
				break;
		}

		Send(outStream, client);
	}

	void Server::SendActionReject(const ClientPtr& client, uint8_t sequence, uint32_t objectId) {
		BitStream outStream(57);
		outStream.Write(PacketID::ActionCommandResponse);

		// Type 2 with the hero at offset 4 and user data 0xffffffff, as Darkspin's Reject sends it.
		// The client drops its prediction for this sequence (the 0x02 case of the response handler).
		Write<uint8_t>(outStream, sequence);
		Write<uint8_t>(outStream, 0x02);
		Write<uint8_t>(outStream, 0x00);
		Write<uint8_t>(outStream, 0x00);
		Write<uint32_t>(outStream, objectId);
		Write<uint32_t>(outStream, 0);
		Write<uint32_t>(outStream, 0);
		for (int i = 0; i < 4; ++i) {
			Write<uint64_t>(outStream, 0);
		}
		Write<uint32_t>(outStream, 0);
		Write<uint32_t>(outStream, 0xFFFFFFFF);

		Send(outStream, client);
	}

	void Server::SendActionPursuit(const ClientPtr& client, uint8_t sequence, uint32_t objectId) {
		BitStream outStream(57);
		outStream.Write(PacketID::ActionCommandResponse);

		// The layout of the accepted response, with type 0x08 and the hero at offset 4 (as Darkspin sends it).
		Write<uint8_t>(outStream, sequence);
		Write<uint8_t>(outStream, 0x08);
		Write<uint8_t>(outStream, 0x00);
		Write<uint8_t>(outStream, 0x00);
		Write<uint32_t>(outStream, objectId);
		for (int i = 0; i < 6; ++i) {
			Write<uint64_t>(outStream, 0);
		}

		Send(outStream, client);
	}

	void Server::SendActionCommandResponse(const ClientPtr& client, const AbilityCommandResponse& data, uint8_t sequence) {
		BitStream outStream(57);
		outStream.Write(PacketID::ActionCommandResponse);

		// The client only accepts the response for its pending command if this matches (byte_143FD6E)
		Write<uint8_t>(outStream, sequence);
		Write<uint8_t>(outStream, 0x01);
		Write<uint8_t>(outStream, 0x00); // unused
		Write<uint8_t>(outStream, 0x00); // unused

		Write<uint32_t>(outStream, data.abilityId);
		Write<uint32_t>(outStream, 1);
		Write<uint32_t>(outStream, 0); // unused

		auto time = mGame.GetTime();
		Write<uint64_t>(outStream, time); // start of the cast ([esi+20h], [esi+24h]) sub_4E1FE0
		Write<uint64_t>(outStream, time + data.timeImmobilized); // ([esi+28h], [esi+2Ch])
		Write<uint64_t>(outStream, time + data.cooldown); // arg_0 -> sub_9D7A00_3 (packed as 64 bit)
		Write<uint64_t>(outStream, time + data.sharedCooldown); // when its other abilities can go (0x4d64d0)

		Write<uint32_t>(outStream, 0); // unused
		Write<uint32_t>(outStream, data.userData);

		Send(outStream, client);
	}

	void Server::SendObjectJump(
		const ClientPtr& client, const Game::ObjectPtr& object, const glm::vec3& destination, const glm::vec3& direction,
		float speed, float minJumpHeight, float maxJumpHeight, float rangeToHitMaxJumpHeight
	) {
		BitStream outStream(45);
		outStream.Write(PacketID::ObjectJump);

		Write<uint32_t>(outStream, object->GetId());
		Write(outStream, destination);
		Write(outStream, direction);
		Write(outStream, speed);
		Write(outStream, minJumpHeight);
		Write(outStream, maxJumpHeight);
		Write(outStream, rangeToHitMaxJumpHeight);

		Send(outStream, client);
	}

	void Server::SendObjectTeleport(const ClientPtr& client, const Game::ObjectPtr& object, const glm::vec3& position, const glm::quat& orientation) {
		BitStream outStream(33);
		outStream.Write(PacketID::ObjectTeleport);

		Write<uint32_t>(outStream, object->GetId());
		Write(outStream, position);
		Write(outStream, orientation);

		Send(outStream, client);
	}

	void Server::SendObjectPlayerMove(const ClientPtr& client, const Game::ObjectPtr& object, const Game::Locomotion& locomotionData) {
		// 100%
		BitStream outStream(81);
		outStream.Write(PacketID::ObjectPlayerMove);

		Write<uint32_t>(outStream, object->GetId());
		Write<uint32_t>(outStream, locomotionData.GetGoalFlags());
		Write(outStream, locomotionData.GetGoalPosition());
		Write(outStream, locomotionData.GetFacing());
		Write(outStream, locomotionData.GetExternalLinearVelocity());
		Write(outStream, locomotionData.GetExternalForce());
		Write<float>(outStream, locomotionData.GetAllowedStopDistance());
		Write<float>(outStream, locomotionData.GetDesiredStopDistance());
		Write(outStream, locomotionData.GetTargetPosition());
		Write<uint32_t>(outStream, locomotionData.GetTargetId());

		Send(outStream, client);
	}

	void Server::SendForcePhysicsUpdate(const ClientPtr& client, const Game::ObjectPtr& object) {
		// 100%
		if (!object) {
			return;
		}

		BitStream outStream(41);
		outStream.Write(PacketID::ForcePhysicsUpdate);

		Write(outStream, object->GetId());
		Write(outStream, object->GetPosition());
		Write(outStream, glm::eulerAngles(object->GetOrientation()));
		Write(outStream, object->GetLinearVelocity());

		Send(outStream, client);
	}

	void Server::SendPhysicsChanged(const ClientPtr& client, const Game::ObjectPtr& object, bool hasCollision) {
		// 100%
		if (!object) {
			return;
		}

		BitStream outStream(6);
		outStream.Write(PacketID::PhysicsChanged);

		Write(outStream, object->GetId());
		Write(outStream, hasCollision);

		Send(outStream, client);
	}

	void Server::SendLocomotionDataUpdate(const ClientPtr& client, const Game::ObjectPtr& object, const Game::Locomotion& locomotionData) {
		// 100%
		if (!object) {
			return;
		}

		BitStream outStream(8);
		outStream.Write(PacketID::LocomotionDataUpdate);

		Write<uint32_t>(outStream, object->GetId());
		locomotionData.WriteReflection(outStream);

		Send(outStream, client);
	}

	void Server::SendLocomotionMove(const ClientPtr& client, const Game::ObjectPtr& object, const Game::Locomotion& locomotionData) {
		if (!object) {
			return;
		}

		BitStream outStream(8);
		outStream.Write(PacketID::LocomotionDataUpdate);

		Write<uint32_t>(outStream, object->GetId());
		locomotionData.WriteMoveReflection(outStream);

		Send(outStream, client);
	}

	void Server::SendLocomotionDataUnreliableUpdate(const ClientPtr& client, const Game::ObjectPtr& object, const glm::vec3& position) {
		// 100%
		if (!object) {
			return;
		}

		BitStream outStream(0x10);
		outStream.Write(PacketID::LocomotionDataUnreliableUpdate);

		Write<uint32_t>(outStream, object->GetId());
		Write(outStream, position);

		Send(outStream, client);
	}

	void Server::SendAttributeDataUpdate(const ClientPtr& client, const Game::ObjectPtr& object, const Game::Attributes& attributes, Game::Extent extent) {
		// 100%
		if (!object) {
			return;
		}

		BitStream outStream(8);
		outStream.Write(PacketID::AttributeDataUpdate);

		Write<uint32_t>(outStream, object->GetId());
		attributes.WriteReflection(outStream, extent);

		Send(outStream, client);
	}

	void Server::SendCombatantDataUpdate(const ClientPtr& client, const Game::ObjectPtr& object, const Game::CombatantData& combatantData) {
		// 100%
		if (!object) {
			return;
		}

		BitStream outStream(8);
		outStream.Write(PacketID::CombatantDataUpdate);

		Write<uint32_t>(outStream, object->GetId());
		combatantData.WriteReflection(outStream);

		Send(outStream, client);
	}

	void Server::SendInteractableDataUpdate(const ClientPtr& client, const Game::ObjectPtr& object, const Game::InteractableData& interactableData) {
		// 100%
		if (!object) {
			return;
		}

		BitStream outStream(8);
		outStream.Write(PacketID::InteractableDataUpdate);

		Write<uint32_t>(outStream, object->GetId());
		interactableData.WriteReflection(outStream);

		Send(outStream, client);
	}

	void Server::SendAgentBlackboardUpdate(const ClientPtr& client, const Game::ObjectPtr& object, const Game::AgentBlackboard& agentBlackboard) {
		// 100%
		if (!object) {
			return;
		}

		BitStream outStream(8);
		outStream.Write(PacketID::AgentBlackboardUpdate);

		Write<uint32_t>(outStream, object->GetId());
		agentBlackboard.WriteReflection(outStream);

		Send(outStream, client);
	}

	void Server::SendLootDataUpdate(const ClientPtr& client, const Game::ObjectPtr& object, const Game::LootData& lootData) {
		// 100%
		if (!object) {
			return;
		}

		BitStream outStream(8);
		outStream.Write(PacketID::LootDataUpdate);

		Write<uint32_t>(outStream, object->GetId());
		lootData.WriteReflection(outStream);

		Send(outStream, client);
	}

	void Server::SendCooldownUpdate(const ClientPtr& client, const Game::ObjectPtr& object, uint32_t id, uint64_t start, uint32_t duration) {
		// 100%
		if (!object) {
			return;
		}

		BitStream outStream(8);
		outStream.Write(PacketID::CooldownUpdate);

		Write<uint32_t>(outStream, object->GetId());
		Write<uint32_t>(outStream, id);
		Write<uint32_t>(outStream, 0); // unused
		Write<uint64_t>(outStream, duration);
		Write<uint64_t>(outStream, start);
		// When its other abilities can go (0x4d6320); 0 leaves it as it is
		const auto time = mGame.GetTime();
		const auto shared = object->GetCooldowns().SharedLeft(time);
		Write<uint64_t>(outStream, shared > 0 ? time + shared : 0);
		
		Send(outStream, client);
	}

	void Server::SendServerEvent(const ClientPtr& client, const Game::ServerEventBase& serverEvent) {
		// 100%
		BitStream outStream(8);
		outStream.Write(PacketID::ServerEvent);

		serverEvent.WriteReflection(outStream);

		Send(outStream, client);
	}

	void Server::SendActionCommandMessages(const ClientPtr& client, const Game::PlayerPtr& player) {
		// 100%
		BitStream outStream(0x38);
		outStream.Write(PacketID::ActionCommandMsgs);

		//

		Send(outStream, client);
	}

	void Server::SendCombatEvent(const ClientPtr& client, const Game::CombatEvent& combatEvent) {
		// 100%
		BitStream outStream(8);
		outStream.Write(PacketID::CombatEvent);

		combatEvent.WriteReflection(outStream);

		Send(outStream, client);
	}

	void Server::SendModifierCreated(const ClientPtr& client, const Game::ObjectPtr& object, const Game::ModifierInstance& modifier) {
		if (!object) {
			return;
		}

		BitStream outStream(8);
		outStream.Write(PacketID::ModifierCreated);

		Write<uint32_t>(outStream, object->GetId());
		Write<uint32_t>(outStream, modifier.spec.guid);
		Write<uint32_t>(outStream, modifier.id);
		Write<uint32_t>(outStream, modifier.spec.durationMs);
		Write<uint32_t>(outStream, 0); // Overdrive
		Write<uint32_t>(outStream, modifier.stackCount);
		Write<uint64_t>(outStream, modifier.startMs);
		Write<uint32_t>(outStream, 0); // NPC affix asset, for elites
		Write<bool>(outStream, modifier.spec.bound);

		Send(outStream, client);
	}

	void Server::SendModifierUpdated(const ClientPtr& client, const Game::ObjectPtr& object, uint32_t modifierId, uint64_t timestamp, uint32_t stackCount, bool bind) {
		// 100%
		if (!object) {
			return;
		}

		BitStream outStream(0x15);
		outStream.Write(PacketID::ModifierUpdated);

		Write<uint32_t>(outStream, object->GetId());
		Write<uint32_t>(outStream, modifierId);
		Write<uint64_t>(outStream, timestamp); // All bits set keeps the start time the client has
		Write<uint32_t>(outStream, stackCount);
		Write<bool>(outStream, bind);

		Send(outStream, client);
	}

	void Server::SendModifierDeleted(const ClientPtr& client, const Game::ObjectPtr& object, uint32_t modifierId) {
		// 100%
		if (!object) {
			return;
		}

		BitStream outStream(8);
		outStream.Write(PacketID::ModifierDeleted);

		Write<uint32_t>(outStream, object->GetId());
		Write<uint32_t>(outStream, modifierId);

		Send(outStream, client);
	}

	void Server::SendAnimationState(const ClientPtr& client, const Game::ObjectPtr& object, uint32_t state, uint64_t timestamp, bool overlay, float scale) {
		BitStream outStream(8);
		outStream.Write(PacketID::SetAnimationState);

		Write<uint32_t>(outStream, object->GetId());
		Write<uint32_t>(outStream, state);
		Write<uint64_t>(outStream, timestamp);
		Write<bool>(outStream, overlay);
		Write<float>(outStream, scale);
		Write<uint32_t>(outStream, 0); // The client's own sender leaves this at zero

		Send(outStream, client);
	}

	void Server::SendObjectGfxState(const ClientPtr& client, const Game::ObjectPtr& object, uint32_t state, uint64_t timestamp) {
		BitStream outStream(8);
		outStream.Write(PacketID::SetObjectGfxState);

		Write<uint32_t>(outStream, object->GetId());
		Write<uint32_t>(outStream, state);
		Write<uint64_t>(outStream, timestamp);

		Send(outStream, client);
	}

	void Server::SendGamePrepareForStart(const ClientPtr& client) {
		if (!client->SetGameState(GameState::PreDungeon)) {
			return;
		}

		/*
			markerSets
				default
				levelshop
				design
				objects
				environment
				plants
				trees
				lights
				VFX
				design_blocks
				ai
				smartobjects
				Audio
				animators
				audio_ambient
				animation_common
				boss_arena_layer

				heat_map_camera
				Affix
				treesA
				treesB
				grass
				animation
				canopy
				Decal
				blobshadows
				Obelisks_1
				Obelisks_2
				Obelisks_3
				smart_objects_1
				smart_objects_2
				smart_objects_3
				AI_Wanderer
				AI_spike_(1-N)(a-c)
				AI_Horde_(1-N)
				PrettyGrass
				AI_Wanderers(A-C)
				designblocks
		*/

		const auto& chainData = mGame.GetChainData();

		// Packet size: 0x10
		BitStream outStream(8);
		outStream.Write(PacketID::GamePrepareForStart);

		bool start = true;
		if (start) {
			// sub_9DB270(_, _, markerset, last_value);

			Write<uint32_t>(outStream, chainData.GetLevel()); // level file
			Write<uint32_t>(outStream, chainData.GetLayoutSeed());
			Write<uint32_t>(outStream, 1); // before this updates its set to 8... unknown use. (argC in sub_9C2590, arg8 in sub_9DB650) 0b1011
			// 0bABCD | 1 bit per player?

			// level index? must be (>= 0 && <= 72)
			Write<uint32_t>(outStream, chainData.GetLevelIndex());
		} else {
			Write<uint32_t>(outStream, 0);
			Write<uint32_t>(outStream, 0);
			Write<uint32_t>(outStream, 0);
			Write<uint32_t>(outStream, chainData.GetLevelIndex());
		}

		Send(outStream, client);
	}

	void Server::SendGameStart(const ClientPtr& client) {
		if (client->GetGameState() != GameState::PreDungeon || !client->SetGameState(GameState::Dungeon)) {
			std::cout << "Could not start game, wrong state." << std::endl;
			return;
		}

		const auto& chainData = mGame.GetChainData();

		// Packet size: 0x04
		BitStream outStream(8);
		outStream.Write(PacketID::GameStart);

		// level index? must be (>= 0 && <= 72)
		Write<uint32_t>(outStream, chainData.GetLevelIndex());

		Send(outStream, client);
	}

	void Server::SendArena(const ClientPtr& client, PacketID message, const ArenaMessages::Body& body) {
		BitStream outStream(static_cast<unsigned int>(body.size() + 1));
		outStream.Write(message);
		for (const auto byte : body) {
			Write<uint8_t>(outStream, byte);
		}
		Send(outStream, client);
	}

	void Server::SendToArenaLobby() {
		for (const auto& [_, client] : mClients) {
			if (client->SetGameState(GameState::ArenaLobby)) {
				SendArena(client, PacketID::ArenaGameMsgs, ArenaMessages::GoToLobby());
			}
		}
	}

	void Server::SendToArenaResults() {
		for (const auto& [_, client] : mClients) {
			if (client->SetGameState(GameState::ArenaRoundResults)) {
				SendArena(client, PacketID::ArenaGameMsgs, ArenaMessages::GoToResults());
			}
		}
	}

	void Server::SendArenaLobby(const ClientPtr& client) {
		// The lobby stays empty until the client has every player's record, and one may still be on its way.
		for (const auto& [_, player] : mGame.GetPlayers()) {
			player->Introduce();
			mGame.SendLabsPlayerUpdate(player);
		}
		SendArena(client, PacketID::ArenaLobbyMsgs, ArenaMessages::Lobby(mGame.DescribeArena(), true));
	}

	void Server::OnArenaPlayerMsgs(const ClientPtr& client) {
		ArenaMessages::Body body(mInStream.GetNumberOfUnreadBits() / 8);
		for (auto& byte : body) {
			Read<uint8_t>(mInStream, byte);
		}
		const auto command = ArenaMessages::Read(body);
		if (!command || !mGame.GetArena() || !client->GetPlayer()) {
			return;
		}
		if (command->kind != ArenaPlayerCommand::Kind::ChoseSquad && !client->TakePageQuestion()) {
			return;
		}
		switch (command->kind) {
			case ArenaPlayerCommand::Kind::InLobby: SendArenaLobby(client); break;
			case ArenaPlayerCommand::Kind::InResults: SendArena(client, PacketID::ArenaResultsMsgs, ArenaMessages::Results(mGame.DescribeArena())); break;
			case ArenaPlayerCommand::Kind::ChoseSquad: ChooseSquad(client, command->squadId); break;
		}
	}

	void Server::SendChainVoteMessages(const ClientPtr& client, uint8_t value) {
		// Packet size: 0x04
		BitStream outStream(8);
		outStream.Write(PacketID::ChainVoteMsgs);

		/*
			0 = 0x151 bytes of data
			1 = 0x04 bytes of data (show planet info + countdown)
			2 = 0x01 bytes of data (StayInParty + go to CashOut)
		*/

		// In seconds, as in films of the original. At 0 the client waits for the server, and its page still works.
		// The server cannot tell which squad or page is on the screen, so it leaves the choice open.
		constexpr float countdown = 150.f;

		Write<uint8_t>(outStream, value);
		switch (value) {
			case 0: {
				mGame.GetChainData().SetTimeRemaining(countdown);
				mGame.GetChainData().WriteTo(outStream);
				break;
			}

			case 1: {
				Write<float>(outStream, countdown);
				break;
			}

			case 2: {
				Write<bool>(outStream, IsPartyGoingHome());
				break;
			}
		}

		Send(outStream, client);
	}

	// With no, the client leaves its party before it shows the rewards. That is right only while others fly on.
	bool Server::IsPartyGoingHome() const {
		return mGame.GetMissionEnd().WasShared()
			&& !mPartySteps.HasAnyReached(Game::PartySteps::Step::SquadChosen, mGame.GetRoster().GetPlaces());
	}

	void Server::ShowMissionResults(const ClientPtr& client) {
		// As Darkspin does it: the client fades out, and then asks for the planet itself.
		client->SetGameState(GameState::ChainVoting);
		auto& state = client->GetGameStateData();
		state.state = static_cast<uint32_t>(GameState::ChainVoting);
		state.type = Blaze::GameType::Chain;
		SendGameState(client, state);
		SendChainGame(client, 0);
	}

	void Server::SendChainCashOutMessages(const ClientPtr& client) {
		BitStream outStream(8);
		outStream.Write(PacketID::ChainCashOutMsgs);

		Write<uint8_t>(outStream, 0);
		mGame.GetCashOutData().WriteTo(outStream);

		Send(outStream, client);
	}

	void Server::WriteObjectives(BitStream& stream, bool isLevelOver) const {
		const auto records = mGame.GetObjectives().GetRecords(isLevelOver);
		Write<uint8_t>(stream, static_cast<uint8_t>(records.size()));
		for (const auto& record : records) {
			WriteObjective(stream, record);
		}
	}

	void Server::WriteObjective(BitStream& stream, const Game::ObjectiveRecord& record) {
		Write<uint32_t>(stream, record.id);
		for (const auto medal : record.medals) {
			Write<uint8_t>(stream, static_cast<uint8_t>(medal));
		}
		for (const auto& numbers : record.numbers) {
			for (const auto number : numbers) {
				Write<uint32_t>(stream, number);
			}
		}
	}

	// One more in the middle of a level (0x537bf0). The client shows its clock while it has the time objective (0x423120).
	void Server::SendObjectiveAdd(const ClientPtr& client, const Game::ObjectiveRecord& added) {
		BitStream outStream(8);
		outStream.Write(PacketID::ObjectiveAdd);

		WriteObjective(outStream, added);

		Send(outStream, client);
	}

	void Server::SendObjectivesInitForLevel(const ClientPtr& client) {
		BitStream outStream(8);
		outStream.Write(PacketID::ObjectivesInitForLevel);

		WriteObjectives(outStream, false);

		Send(outStream, client);
	}

	void Server::SendObjectiveUpdate(const ClientPtr& client, const Game::ObjectiveUpdate& update) {
		BitStream outStream(8);
		outStream.Write(PacketID::ObjectiveUpdated);

		Write<uint32_t>(outStream, update.id);
		Write<uint8_t>(outStream, update.player);
		Write<uint8_t>(outStream, static_cast<uint8_t>(update.medal));
		Write<uint32_t>(outStream, update.voiceover);
		Write<bool>(outStream, update.isShown);
		for (const auto number : update.numbers) {
			Write<uint32_t>(outStream, number);
		}

		Send(outStream, client);
	}

	void Server::SendObjectivesComplete(const ClientPtr& client) {
		BitStream outStream(8);
		outStream.Write(PacketID::ObjectivesComplete);

		WriteObjectives(outStream, true);
		for (const auto& medals : mGame.GetObjectives().CountMedals()) {
			Write<uint8_t>(outStream, 0);
			Write<uint8_t>(outStream, medals.gold);
			Write<uint8_t>(outStream, medals.silver);
			Write<uint8_t>(outStream, medals.bronze);
		}

		Send(outStream, client);
	}

	void Server::SendPartyMergeComplete(const ClientPtr& client) {
		// This packet also "sends" debug ping automatically
		BitStream outStream(8);
		outStream.Write(PacketID::PartyMergeComplete);

		Write<uint64_t>(outStream, utils::get_unix_time());

		Send(outStream, client);
	}

	void Server::SendReloadLevel(const ClientPtr& client) {
		// 100%
		BitStream outStream(8);
		outStream.Write(PacketID::ReloadLevel);

		// add some sort of callback to reload all objects etc

		Send(outStream, client);
	}

	void Server::SendCrystalMessage(const ClientPtr& client, uint8_t moveType, uint32_t slot, uint32_t newSlot, const Game::Catalyst& catalyst) {
		BitStream outStream(8);
		outStream.Write(PacketID::CrystalMessage);
		
		Write<uint8_t>(outStream, moveType); // ok
		if (moveType == 0) {
			Write<uint32_t>(outStream, newSlot);
			// Write<uint32_t>(outStream, utils::hash_id("AttackSpeedCrystal"));
			Write<uint32_t>(outStream, catalyst.GetNounId());
			Write<uint32_t>(outStream, static_cast<uint32_t>(catalyst.GetRarity())); // ok
			Write<uint32_t>(outStream, static_cast<uint32_t>(catalyst.GetColor())); // ok
			Write<uint32_t>(outStream, 0);
			Write<uint32_t>(outStream, 0);
			Write<uint32_t>(outStream, 0);
		} else {
			Write<uint32_t>(outStream, 0);
			Write<uint32_t>(outStream, 0);
			Write<uint32_t>(outStream, 0);
			Write<uint32_t>(outStream, 0);
			Write<uint32_t>(outStream, 0);
			Write<uint32_t>(outStream, slot);
			Write<uint32_t>(outStream, newSlot);
		}

		
		/* Write<uint32_t>(outStream, moveType);
		Write<uint8_t>(outStream, 0);
		Write<uint32_t>(outStream, 0);
		Write<uint32_t>(outStream, static_cast<uint32_t>(color));
		Write<uint32_t>(outStream, static_cast<uint32_t>(rarity));
		Write<uint32_t>(outStream, slot);
		Write<uint32_t>(outStream, newSlot);
		Write<uint32_t>(outStream, 0); */
		

		Send(outStream, client);
	}

	void Server::SendQuickGame(const ClientPtr& client) {
		BitStream outStream(8);
		outStream.Write(PacketID::QuickGameMsgs);

		// honestly im not 100% sure yet, ignore all
		// if true: [set state Spaceship]
		bool reset = true;
		Write<bool>(outStream, reset);

		Send(outStream, client);
	}

	void Server::SendChainGame(const ClientPtr& client, uint8_t state) {
		BitStream outStream(8);
		outStream.Write(PacketID::ChainGameMsgs);

		// 9500
		/*
			state:
				0 = unk (fade to black) // [set state ChainVote]
				1 = mission failed // [set state GameOver]
				2 = observer? (seems to do nothing)
		*/
		Write<uint8_t>(outStream, state);

		Send(outStream, client);
	}

	void Server::SendJuggernautGame(const ClientPtr& client) {
		BitStream outStream(8);
		outStream.Write(PacketID::JuggernautGameMsgs);

		uint8_t value = 3;
		Write<uint8_t>(outStream, value);

		if (value == 3) {
			// Values set to cGameUI
			Write<uint8_t>(outStream, 0x00); // ui+2
			Write<uint16_t>(outStream, 0x0001); // ui+4
			Write<uint16_t>(outStream, 0x0002); // ui+6
			Write<uint16_t>(outStream, 0x0003); // ui+8
		} else if (value == 5) {
			// [set state JuggernautResults]
			// client internal
		}

		Send(outStream, client);
	}

	void Server::SendKillRaceGame(const ClientPtr& client) {
		BitStream outStream(8);
		outStream.Write(PacketID::KillRaceGameMsgs);

		uint8_t value = 7;
		Write<uint8_t>(outStream, value);

		if (value == 7) {
			// Values seem completely unused?
			Write<uint32_t>(outStream, 0x00000001); // [eax]
			Write<uint16_t>(outStream, 0x0002); // [eax+4]
			Write<uint8_t>(outStream, 0x03); // [eax+6]
		} else if (value == 9) {
			// [set state KillRaceResults]
			// client internal
		}

		Send(outStream, client);
	}

	void Server::SendCinematic(const ClientPtr& client, float seconds, const glm::vec3& focus, float radius) {
		BitStream outStream(8);
		outStream.Write(PacketID::CinematicMsgs);

		Write<uint64_t>(outStream, static_cast<uint64_t>(seconds * 1000.f));
		Write(outStream, focus);
		Write<float>(outStream, radius);

		Send(outStream, client);
	}

	void Server::SendGravityForce(const ClientPtr& client, uint32_t object, const GravityForce& force) {
		BitStream outStream(8);
		outStream.Write(PacketID::GravityForceUpdate);

		Write<uint32_t>(outStream, object);
		force.WriteReflection(outStream);

		Send(outStream, client);
	}

	void Server::SendExternalForce(const ClientPtr& client, const Game::ObjectPtr& object) {
		BitStream outStream(8);
		outStream.Write(PacketID::LocomotionDataUpdate);

		Write<uint32_t>(outStream, object->GetId());
		object->GetLocomotionData()->WriteForceReflection(outStream);

		Send(outStream, client);
	}

	void Server::SendTutorialComplete(const ClientPtr& client, uint32_t experience) {
		// Kind 0. The client takes no experience for a tutorial that was not finished.
		BitStream outStream(8);
		outStream.Write(PacketID::TutorialGameMsgs);
		Write<uint8_t>(outStream, 0);
		Write<uint32_t>(outStream, experience);

		Send(outStream, client);
	}

	void Server::SendDebugPing(const ClientPtr& client) {
		// 100%
		BitStream outStream(8);
		outStream.Write(PacketID::DebugPing);

		Write<uint64_t>(outStream, utils::get_unix_time());

		Send(outStream, client);
	}

	void Server::AskForReaders() {
		for (const auto& [_, client] : mClients) {
			if (client->GetGameState() == GameState::Dungeon && !client->IsBot()) {
				client->GetPings().Ask(PingQueue::Question::CreaturesRead);
				SendDebugPing(client);
			}
		}
	}

	bool Server::IsWaitingForReaders() const {
		return std::ranges::any_of(mClients, [](const auto& entry) {
			const auto& client = entry.second;
			return client->GetGameState() == GameState::Dungeon && client->GetPings().IsWaitingFor(PingQueue::Question::CreaturesRead);
		});
	}

	void Server::SendTestPacket(const ClientPtr& client, MessageID id, const std::vector<uint8_t>& data) {
		BitStream outStream(8);
		outStream.Write(id);
		for (auto byte : data) {
			outStream.Write(byte);
		}
		Send(outStream, client);
	}
}
