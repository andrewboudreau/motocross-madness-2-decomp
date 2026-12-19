// Recorder.h
//
// The replay recorder. VCRInterface records a race to a VCR file and plays
// it back; a worker thread does the file work, driven through eleven events
// and a critical section, and recorded frames pass through a VCR ring
// (VCR.h). KrustyVCR derives from it.
#ifndef RECORDER_H
#define RECORDER_H

#include <windows.h>

#include "GameObject.h"

class VCR;

// The head of the record buffer (recordBuffer): Tick reads a time in seconds
// and a count from it.
struct RecorderRecordHeader {
    float time;                           // seconds; recordTimeMs holds it in ms
    // BikeRace::recordTickCount: the type -1 record is the recordTickTime,
    // recordTickCount, recordTickRecordCount triple BikeRace::Tick queues.
    //! codegen: the placeholder name keeps BikeRace.obj's COMDAT order -> NAMING.md#records-nothing-types-and-write-only-values-2026-12-19
    int field_0x04;
    int count;
};

// The record callback (recordCallback). Tick passes -2 and -3 as `kind` for
// control calls; the result selects its next step.
typedef int (*RecorderCallbackProc)(int kind, void* data, int flag, int recorderId, int* keep, int time,
                                       int* milliseconds);

// What Start passes to the worker thread (threadParameters).
struct RecorderThreadParameters {
    int header;                           // the file header the worker writes or reads, a pointer
    int headerSize;
    int fileName;                         // VCR tape file name, a pointer
    class VCRInterface* owner;
};

// The VCR file object (vcrFile, VCRfile.h): the worker thread calls its
// methods, and its memory flag selects a 10 ms (else 200 ms) poll interval.
class VCRFile;

class VCRInterface : public GameObject {
public:
    VCRInterface();
    virtual ~VCRInterface();
    virtual int Tick(float frameTime);

    // Signals `event` and polls every `interval` ms until the
    // worker acknowledges (workerAcknowledged).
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
    void Seek(unsigned int milliseconds); // signals seekEvent, pendingSceneTime = seconds
    void Rewind();                        // clears the positions, signals rewindEvent

    HANDLE workerThread;
    HANDLE writeEvent;                    // worker event 0, writes the filled ring slots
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
    unsigned int workerThreadId;
    CRITICAL_SECTION lock;
    int recordMode;                       // 0 records, 1 plays back, 2 appends to the file
    void* recordBuffer;                     // 1024 bytes, for playback
    RecorderCallbackProc recordCallback;
    int recordPending;                        // Tick hands the last taken record to the callback again while set (set on its answers 3 and 5)
    int readingReverse;                       // set when the callback answers 11 at a record end; Tick then reads backwards until it stops
    unsigned char field_0x8c[0x90 - 0x8c];
    RecorderThreadParameters threadParameters;
    int recordType;                           // type of the last taken record (QueueRecord's first header word; -1 marks a tick record)
    int recordId;                             // the last taken record's second header word (the sender's network id)
    int recordPosition;                       // ring position of the last taken tick record (AppendPosition)
    VCRFile* vcrFile;
    VCR* frameRing;
    int isStopped;
    int isBusy;
    int fileReady;                        // set by the worker once the file is open (events 1, 2, 6..8); Tick waits for it
    int readsReset;                       // set by worker event 8; Tick then restarts the reverse read
    int reverseReadRestarted;             // set when Tick restarted the reverse read
    int workerAcknowledged;
    int sceneTimePending;                 // set by Seek and Rewind; BikeRace's Tick applies and clears it
    float pendingSceneTime;               // seconds
    int recordTimeMs;                       // record time in ms (worker event 5, Tick)
};

#endif
