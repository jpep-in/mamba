/*
 * Copyright (C) 2026  Jonathan Pepin
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * MambaTest: diagnostic application of the bench. Writes its results as
 * text on the modem port (.AOut) between the MAMBA-BEGIN and MAMBA-END
 * markers, then shuts the machine down. In connect mode it only mounts the
 * SMB volume and returns to the Finder, as the Chooser would.
 */
#include <Memory.h>
#include <Multiverse.h>

#include <string.h>

#include "driver_client.h"
#include "environment_report.h"
#include "read_semantics.h"
#include "system_files.h"
#include "test_report.h"
#include "tests.h"

enum { kApplLimit = 0x130, kExtraStack = 40 * 1024L };

/* Connect mode, for tests in the real Finder: the SMB volume stays mounted. */
static void run_connect_mode(void)
{
    uint32_t host;
    uint16_t echo_port, smb_port;
    char share[32];

    line("connect mode: SMB volume left mounted for the Finder");
    if (!read_bench_share(share, sizeof(share)))
        strcpy(share, kWitnessShare);
    if (read_bench_host(&host, &echo_port, &smb_port) && smb_port != 0)
        test_resident_smb(host, smb_port, share, 0);
    else
        line("connect mode: no SMB server in \"Mamba Host\"");
}

/* Connect loop: the resident client connects and disconnects "Mamba Loop"
 * times, then the Macintosh is shut down. */
static void run_connect_loop(long count)
{
    uint32_t host;
    uint16_t echo_port, smb_port;
    char share[32];

    if (!read_bench_share(share, sizeof(share)))
        strcpy(share, kWitnessShare);
    if (read_bench_host(&host, &echo_port, &smb_port) && smb_port != 0)
        test_connect_loop(host, smb_port, share, count);
    else
        line("connect loop: no SMB server in \"Mamba Host\"");
    report_summary("total");
}

int main(void)
{
    long loops;

    /* 48 KB stack: libsmb2 has frames above 2 KB (experiments/libsmb2
     * probe), an application has 8 KB by default. */
    SetApplLimit(*(Ptr *)kApplLimit - kExtraStack);
    MaxApplZone();
    /* The Toolbox, for GetNextEvent: under System 7 the driver's accRun
     * comes from the event calls (smb_resilience_tests.c). */
    InitGraf(&qd.thePort);
    InitFonts();
    InitWindows();
    InitMenus();
    TEInit();
    InitDialogs(NULL);
    InitCursor();
    report_open();
    line("MAMBA-BEGIN MambaTest 0.1");
    if (connect_mode_requested()) {
        run_connect_mode();
        line("MAMBA-END");
        return 0;                                           /* ExitToShell: back to the Finder */
    }
    if (bench_mode_requested()) {
        run_bench_mode();
        report_summary("total");
        line("MAMBA-END");
        ShutDwnPower();
        return 0;
    }
    if ((loops = connect_loop_count()) > 0) {
        run_connect_loop(loops);
        line("MAMBA-END");
        ShutDwnPower();
        return 0;
    }
    report_environment();
    report_volumes();
    report_drives();
    report_drivers();
    report_system_heap("before the network");
    report_ethernet();
    report_signing_cost();
    test_hfs_read_semantics();      /* the reference for the volumes' checks */
    test_network();                 /* first: the RAM volume tests end with the uninstall */
    test_ram_volume();
    report_summary("total");
    line("MAMBA-END");
    ShutDwnPower();
    return 0;
}
