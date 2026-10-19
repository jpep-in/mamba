# AS-02 · Deterministic test of the FSQueue path

[Français](../../fr/notes/as-02-deterministic-async-test.md)

Bench: Snow v1.5.0, Plus with 4 MB and SE/30 with 8 MB, System 6.0.8, 6.0.7 and 7.0.1. Follows the note [Asynchronous read and deferred CmdDone](as-01-asynchronous-read.md). Status: run in emulation.

The check "PB put back at the head or in the FSQueue" failed intermittently: about one time in five, then in three cells out of six of the matrix.
- **Cause**: on this bench, the System 6 SCSI driver is synchronous and reads from the cache complete during the call. Even with two local asynchronous reads always queued (1,840 in 30 ticks on the SE/30), the File Manager becomes idle again between two calls. The branch taken on wake-up therefore depends on timing.
- **Now** both branches are checked separately:
  - **File Manager idle**: waiting at rest. The parameter block is put back at the head: one more deferred CmdDone, one more block taken off the queue, no FSQueue insertion.
  - **File Manager busy, simulated**: MambaTest itself sets `FSBusy` ($360) between 20 and 45 ticks, the wake-up taking place at 30. The block must still be queued at 45 ticks. MambaTest then releases `FSBusy` and makes a local `HGetVInfo`: the File Manager runs the FSQueue in order, our block first. Checked: FSQueue insertions +1, completion routine called once, data correct.
  - Under real load, MambaTest now only checks the end of the read and its data, and prints the branch taken: idle in 4 cells out of 6, busy in 2.
- **Matrix** (Plus and SE/30, under 6.0.8, 6.0.7 and 7.0.1): 53 checks out of 53 in every cell, plus four runs on the Plus under 6.0.8 without failure.

## Revisions

| Date | Revision |
| --- | --- |
| 17 October 2026 | Written. |
| 18 October 2026 | Filed by topic as AS-02; links and file names updated. |
| 19 October 2026 | Bench memory corrected: the emulated SE/30 has 8 MB. |
