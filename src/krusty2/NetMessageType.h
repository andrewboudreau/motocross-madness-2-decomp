// NetMessageType.h
//
// The type byte of the game's own network messages: the `type` argument of
// NetworkInterface::Send and SendRaw, which stores it in the message's first
// byte, and the `type` that Game::OnNetworkMessage passes to each game
// object's OnNetworkMessage. DirectPlay's system messages (from 0) carry
// DPSYS_* ids instead (DirectPlayMessages.h). Kept out of Net.h, which
// bikerace.cpp and gameui.cpp include; like DialogEventKind.h, only the units
// that spell the values include this file.
//
// Each value is named for what its sender writes and its receiver does.
// Bit 0x80 makes Send use SendGuaranteed: every other player gets a sequence
// number in the message's third and fourth bytes, and HandleReceivedMessage
// answers with kNetAcknowledge. SendRaw sets bit 0x20 when it appends a
// routing trailer, which StripMessageTrailer clears.
#ifndef NET_MESSAGE_TYPE_H
#define NET_MESSAGE_TYPE_H

enum NetMessageType {
    kNetRacerState = 0x01,       // RacerStateMessage: KrustyBike::SendFullState; BikeRace::OnNetworkMessage stores it
    kNetPlayerState = 0x02,      // PlayerStateMessage: the lobby player's bike, rider and ready flag (MultiPlayerDlg::HandleEvent); MultiPlayerDlg::OnNetworkMessage stores it
    kNetRacerScore = 0x0a,       // RacerScoreMessage: KrustyBike sends its score; BikeRace copies racerScore to the racer's score
    kNetRacerDelta = 0x0d,       // RacerDeltaMessage: KrustyBike::SendStateDelta; BikeRace applies it with KrustyBike::ApplyStateDelta
    kNetLobbySettings = 0x0f,    // LobbySettingsMessage: the host's MultiPlayerDlg::SendSettings
    kNetFollowedRacerRequest = 0x13,  // KrustyBike::SendFollowedRacer with `request`
    kNetAcknowledge = 0x40,      // HandleReceivedMessage's reply to a guaranteed message; QueueMessage passes its sequence to AcknowledgeMessage
    kNetKeepAlive = 0x4b,        // the keep-alive thread's message (the player id in its second int); the receiver stamps NetPlayer::lastKeepAliveTime
    kNetLobbyStart = 0x83,       // LobbyStartMessage: the host's race settings and racer list
    kNetStartTimeStamp = 0x84,   // TimeStampMessage: BikeRace sends it once while networkStartPending; receivers update lowestMessageDelay
    kNetChat = 0x85,             // ChatMessage: a chat line (TrackOverlay::HandleChatKey, MultiPlayerDlg::SendChatLine)
    kNetRacerResults = 0x86,     // RacerResultsMessage: EventManager::SendRacerResults
    kNetFollowedRacer = 0x87,    // KrustyBike::SendFollowedRacer without `request`: the new followed racer (Moto-Tag)
    kNetLeaveRace = 0x89,        // LeaveRaceMessage: ExitDlg; EventManager marks the sender done
    kNetRemovePlayer = 0x8e,     // RemovePlayerMessage: MultiPlayerDlg::RemoveLobbyPlayer; the removed player shows 0x13d1 "The host has removed you."
    kNetSystemChat = 0x92,       // ChatMessage: MultiPlayerDlg::SendSystemChatLine; receivers add it as a line without a player
    kNetPlayerTimedOut = 0xcc,   // the player id in the second int: the host's keep-alive timeout and LoadingDlg::Tick's load failure; EventManager shows the name and 0x13d7 "timed out"
    kNetFileHeader = 0xcd,       // NetFileHeader: HandleReceivedMessage starts a NetFile (BeginReceive)
    kNetFileRemove = 0xce,       // nothing sends it; on receipt HandleReceivedMessage removes and deletes the sender's NetFile
    kNetFileChunk = 0xcf,        // NetFileChunk: NetFile::SendNextChunk; ReceiveChunk
    kNetGuaranteed = 0x80        // type bit: sent with SendGuaranteed and acknowledged
};

#endif
