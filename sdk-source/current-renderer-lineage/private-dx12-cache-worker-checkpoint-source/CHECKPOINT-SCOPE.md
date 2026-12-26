# Private DX12 PSO worker checkpoint

Evidence:
- Measured null-PS pipeline was synchronous 55–75ms on a cold cache; warm
  exact same-route local cache reduced those misses. The on-disk record is a
  portable descriptor/shader reference, not a compiled driver PSO blob.
- ConfigurePipeline queues a record only after its synchronous call returns
  (possibly with failure, same stock behavior) and queues any new VS storage
  record earlier. Async descriptions are still enqueued before worker completion.
- Writer receives records immediately; EndSubmission is the only periodic flush
  request today and it defers a file's flush until that queue is empty. Shutdown
  blocks while signaling writer, but writer returns before draining and queues
  are discarded. This can leave a final in-flight tail or any pending queue
  absent after a freeze/kill. AppendStorageFile invokes seekp each record, which
  may already flush earlier records on MSVC; no evidence of losing all PSOs.
- The accepted long-path adaptation changes shader storage root normalization
  only. It is retained verbatim, along with path helper; prior pipeline-cache
  source SHA256 5164aba052135159565761490f5e17c8a536c3ad63c272027d94ced2bf5a077d.
- Parser keeps validated complete fixed-size pipeline records and truncates
  incomplete/invalid tails on reopen. Shader record not marked written by the
  new worker policy until header and optional ucode payload both append.

Private candidate: 250ms or 64 completed append operations worker-only
checkpoint, checks idle deadline via condvar wait_until only while dirty.
Flush happens outside producer mutex, existing shader-before-pipeline order,
same file format, enqueue behavior, long-path and graceful shutdown behavior.
No FlushFileBuffers (this addresses killed process and user-space bytes, not
power-loss durability), no global timers, no async scheduling changes, no
render waits, no donor distribution. A writer that has not completed an append
is not protected and shutdown still discards the unused queue.

Before promoting, run a Windows synthetic process-kill A/B on disposable
cache files, with the exact platform AppendStorageFile semantics (including
seekp). Exercise one complete 2-write shader record then one pipeline record
without EndSubmission, fixed >250ms postwriter observation then terminate,
bounded hot backlog, clean close and independently flush-requested baseline.
Confirm exact file contents/reopen/torn-tail handling and prerequisite shader
record availability; only claim reduced loss if baseline actually loses records
and candidate preserves the expected validated pair. Then compare matched
DX12 normal driver actual local restart and startup time (no forced killing
of an unrelated/crucial user process; no pressure added to game thread).
