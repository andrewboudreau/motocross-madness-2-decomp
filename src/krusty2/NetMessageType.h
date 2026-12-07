// The type byte of the game's own network messages: the `type` argument of
// NetworkInterface::Send (0x004ac830) and SendRaw (0x004ad280), which stores
// it in the message's first byte, and the `type` that Game slot 17 passes to
// each OnNetworkMessage (slot 24). DirectPlay's system messages (from 0)
// carry DPSYS_* ids instead (DirectPlayMessages.h). Kept out of Net.h, which
// bikerace.cpp and gameui.cpp include; like DialogEventKind.h, only the units
// that spell the values include this file.
//
// Tier 2, names provisional (the reconstruction's; docs/NAMING.md): each
// value is named for what its sender writes and its receiver does.
// Bit 0x80 makes Send use SendGuaranteed (0x004acbc0): every other player
// gets a sequence number at +0x02 and HandleReceivedMessage (0x004afa90)
// answers with kNetAcknowledge. SendRaw sets bit 0x20 when it appends a
// routing trailer, which StripMessageTrailer (0x004abd40) clears.
#ifndef NET_MESSAGE_TYPE_H
#define NET_MESSAGE_TYPE_H

enum NetMessageType {
    kNetRacerState = 0x01,       // RacerStateMessage: KrustyBike::SendFullState (0x00492670); BikeRace::OnNetworkMessage (0x00420040) stores it
    kNetPlayerState = 0x02,      // PlayerStateMessage: the lobby player's bike, rider and ready flag (MultiPlayerDlg::HandleEvent 0x004f4520); MultiPlayerDlg::OnNetworkMessage stores it
    kNetRacerScore = 0x0a,       // RacerScoreMessage: KrustyBike sends its score; BikeRace copies racerScore to the racer's score
    kNetRacerDelta = 0x0d,       // RacerDeltaMessage: KrustyBike::SendStateDelta (0x00492ad0); BikeRace applies it with KrustyBike::ApplyStateDelta (0x004933e0)
    kNetLobbySettings = 0x0f,    // LobbySettingsMessage: the host's MultiPlayerDlg::SendSettings (0x004f2b90)
    kNetFollowedRacerRequest = 0x13,  // KrustyBike::SendFollowedRacer (0x004925a0) with `request`
    kNetAcknowledge = 0x40,      // HandleReceivedMessage's reply to a guaranteed message; QueueMessage passes its sequence to AcknowledgeMessage
    kNetKeepAlive = 0x4b,        // the keep-alive thread's message (player id at +0x04); the receiver stamps NetPlayer::lastKeepAliveTime
    kNetLobbyStart = 0x83,       // LobbyStartMessage: the host's race settings and racer list
    kNetStartTimeStamp = 0x84,   // TimeStampMessage: BikeRace sends it once while networkStartPending; receivers update lowestMessageDelay
    kNetChat = 0x85,             // ChatMessage: a chat line (TrackOverlay::HandleChatKey 0x0051da30, MultiPlayerDlg::SendChatLine 0x004f38a0)
    kNetRacerResults = 0x86,     // RacerResultsMessage: EventManager::SendRacerResults (0x0045f9a0)
    kNetFollowedRacer = 0x87,    // KrustyBike::SendFollowedRacer without `request`: the new followed racer (Moto-Tag)
    kNetLeaveRace = 0x89,        // LeaveRaceMessage: ExitDlg (0x004886e0); EventManager marks the sender done
    kNetRemovePlayer = 0x8e,     // RemovePlayerMessage: MultiPlayerDlg::RemoveLobbyPlayer (0x004f3a10); the removed player shows 0x13d1 "The host has removed you."
    kNetSystemChat = 0x92,       // ChatMessage: MultiPlayerDlg::SendSystemChatLine (0x004f3980); receivers add it as a line without a player
    kNetPlayerTimedOut = 0xcc,   // player id at +0x04: the host's keep-alive timeout and LoadingDlg::Tick's load failure; EventManager shows the name and 0x13d7 "timed out"
    kNetFileHeader = 0xcd,       // NetFileHeader: HandleReceivedMessage starts a NetFile (BeginReceive)
    kNetFileRemove = 0xce,       // no sender reconstructed; HandleReceivedMessage removes and deletes the sender's NetFile
    kNetFileChunk = 0xcf,        // NetFileChunk: NetFile::SendNextChunk (0x004ab1b0); ReceiveChunk
    kNetGuaranteed = 0x80        // type bit: sent with SendGuaranteed and acknowledged
};

#endif
