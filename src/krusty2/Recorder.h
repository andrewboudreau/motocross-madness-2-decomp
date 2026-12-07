#ifndef RECORDER_H
#define RECORDER_H

#include <windows.h>

#include "GameObject.h"

// Reconstruction of part of D:\aardvark\VC\krusty2\recorder.cpp (literal
// __FILE__ at 0x00572b04). Evidence and the per-function table are in
// docs/RECORDER.md.
//
// RTTI: VCRInterface : GameObject (vtable 0x0055778c, 27 slots; overrides
// slot 0, deleting destructor 0x004e7890, and slot 10 0x004e7d60) and
// KrustyVCR : VCRInterface (vtable 0x00550e9c). The recorder runs a worker
// thread (0x004e6f80) that the game drives through eleven events and a
// critical section; recorded frames pass through a VCR ring
// (VCR.h). Names other than the RTTI classes are provisional.

class VCR;

// The record buffer at VCRInterface+0x7c (0x400 bytes): slot 10 reads a time
// in seconds and a count from its head.
struct RecorderRecordHeader {
    float time;                           // seconds; stored at +0xd4 in ms
    int field_0x04;
    int count;
};

// The function pointer at VCRInterface+0x80 (cdecl, seven arguments). Slot 10
// passes -2 and -3 as `kind` for control calls; the result selects its next step.
typedef int (*RecorderCallbackProc)(int kind, void* data, int flag, int recorderId, int* keep, int time,
                                       int* milliseconds);

// What 0x004e7a90 passes to the worker thread (VCRInterface+0x90).
struct RecorderThreadParameters {
    int header;                           // header to write (mode 1), a pointer
    int headerSize;
    int fileName;                         // VCR tape file name, a pointer
    class VCRInterface* owner;
};

// VCRInterface+0xac is the VCR file object (VCRfile.h): the worker thread
// calls its methods, and its memory flag (+0x23c) selects a 10 ms (else
// 200 ms) poll interval.
class VCRFile;

class VCRInterface : public GameObject {
public:
    VCRInterface();
    virtual ~VCRInterface();              // 0x004e78b0 (deleting wrapper 0x004e7890)
    virtual int Tick(float frameTime);

    // Signals `event` and polls every `interval` ms until the
    // worker acknowledges (+0xc8).
    void SignalAndWait(HANDLE event, DWORD interval);
    // Creates the ring (`size`), the events and the worker, then
    // starts `mode` (0, 1 or 2); 0 on failure.
    int Start(int callback, int header, int headerSize, int mode, int fileName,
              unsigned int size, VCRFile* owner);
    // Stores the header for worker event 9 (rewrite it, close
    // the file) and signals it, waiting for the worker with `wait`.
    void CloseFile(int header, int headerSize, int wait);
    // Queues `size` bytes of `data` behind a (type, id, size) header;
    // 0 when full or stopped. Types: 1, 10, 13 and 0x87 bike/net messages, -1 the
    // tick record; id: the sender's network id.
    int QueueRecord(int type, int id, const void* data, unsigned int size);
    // Takes the next queued record and its ring position; 0..4.
    int TakeRecord(int* type, int* id, int* position, void* data, unsigned int* size, int signal);
    void StopReading();                   // signals stopReadingEvent
    void RestartReverseRead();            // empties the ring, signals readReverseEvent
    void Seek(unsigned int milliseconds); // signals seekEvent, +0xd0 = seconds
    void Rewind();                        // clears the positions, signals rewindEvent

    HANDLE workerThread;                    // worker thread
    HANDLE writeEvent;                    // worker event 0, writes the filled ring slots (events: CreateEventA, auto-reset)
    HANDLE createFileEvent;               // event 1, creates the file and writes the header
    HANDLE reopenFileEvent;               // event 2, reopens the file to append
    HANDLE openPlaybackEvent;             // event 4, opens the file for playback
    HANDLE readForwardEvent;              // event 3, reads the next record into the ring
    HANDLE readReverseEvent;              // event 5, reads the record at the previous position
    HANDLE seekEvent;                     // event 6, seeks to the position at the pair cursor
    HANDLE rewindEvent;                   // event 7, seeks to the first position
    HANDLE stopReadingEvent;              // event 8, resets the read events
    HANDLE closeFileEvent;                // event 9, rewrites the header and closes the file
    HANDLE stopEvent;                    // stops the worker
    unsigned int workerThreadId;              // worker thread id
    CRITICAL_SECTION lock;
    int recordMode;                       // mode
    void* recordBuffer;                     // 0x400-byte buffer (mode 1)
    RecorderCallbackProc recordCallback;
    int recordPending;                        // slot 10 hands the last taken record to the callback again while set (set on its answers 3 and 5)
    int readingReverse;                       // set when the callback answers 11 at a record end; slot 10 then reads backwards until it stops
    unsigned char field_0x8c[0x90 - 0x8c];
    RecorderThreadParameters threadParameters;
    int recordType;                           // type of the last taken record (QueueRecord's first header word; -1 marks a tick record)
    int recordId;                             // the last taken record's second header word (the sender's network id)
    int recordPosition;                       // ring position of the last taken tick record (AppendPosition)
    VCRFile* vcrFile;
    VCR* frameRing;
    int isStopped;                       // stopped
    int isBusy;                       // busy
    int fileReady;                        // set by the worker once the file is open (events 1, 2, 6..8); slot 10 waits for it
    int readsReset;                       // set by worker event 8; slot 10 then restarts the reverse read
    int reverseReadRestarted;             // set when slot 10 restarted the reverse read
    int workerAcknowledged;                       // acknowledged by the worker
    int sceneTimePending;                 // set by Seek/Rewind; BikeRace slot 10 applies and clears it
    float pendingSceneTime;               // seconds
    int recordTimeMs;                       // record time in ms (worker event 5, slot 10)
};

#endif
