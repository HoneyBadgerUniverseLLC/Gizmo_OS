# GizmoOS persistent settings

Honey Badger Universe LLC

The Pico 2 W persist2/media2 candidate adds a local, optional Wi-Fi profile.
Use NET/NETPREF.BIN from the USB volume. Existing NETCTL and HTTPSGET
remain compatible. The Pico 2 offline edition never initializes Wi-Fi.

- v, then y: save network after successful join. The app warns that
  credentials are stored unencrypted in RIA flash, and masks the password.
- i: show association, IP, TLS diagnostics and profile status.
- u: reconnect with saved credentials.
- l: disconnect for this boot, keep saved profile.
- f, then y: disconnect, write verified tombstone, erase old profile.
- j: temporary join without replacing saved profile.

The profile is never embedded in the UF2, written to Y, logged or sent to
a companion app. Anyone with physical flash access may recover credentials;
this is not a secure vault. Forget is a logical deletion and flash erase,
not a claim of forensic secure erasure. A flash failure/foreign record
can block save/forget, requiring controlled local recovery. A replacement
profile may leave the previous profile in the other sector until the next
update or forget.

On cold boot, after native kernel release, try the saved network with the
existing bounded join policy (at most two attempts; authentication rejection
is not retried). A lost connection during a session still requires u or a
new manual join. No repeated automatic flash writes. TLS still requires
accurate UTC from a trusted clock; timestamps are not saved as a substitute
for a real-time clock.

The 4 MiB RP2350 flash uses sectors 0x103fd000 and 0x103fe000 only if erased or recognized
as GizmoOS profile sectors, with no image overlap. The final sector at
0x103ff000 is reserved for legacy RIA data; the original recovery snapshot
contains 256 occupied bytes there. media1/persist1 correctly refused to
write when that sector was occupied. The replacement layout preserves it.
The two new sectors were erased in the original recovery snapshot, but
current contents will still be checked by the firmware. Page encoding uses a
sequence, bounds and CRC32, not cryptographic authentication. Readback and
tombstone ordering tested against injected flash faults. Foreign or torn
records fail closed rather than overwriting unknown data. Flash programming
is outside a bus phase, core1 is not launched on RIA, SDK flash-safe execution
is used. Actual flash permissions, timing and cold-boot behavior remain
unqualified. Firmware recovery is TLS4; flashing/erasing other firmware
may affect profile retention.

Dual-processor support and graphics service availability are build-time
defaults, not volatile user settings. Persistent volume, display preferences
and a trusted clock source are subsequent integration work.

### media3 startup timing

Physical media2 testing confirmed a saved profile survives reboot and
manually reconnects with NETPREF `u`. Initial automatic association failed.
The precise driver failure was not captured. media3 schedules automatic
join four seconds after kernel release, grants a short transient-error
grace interval, and retries up to four times with 5/10/20-second backoff
and a 60-second per-attempt association/DHCP window. Authentication
rejection is retried only on the first automatic attempt. Manual joins
retain their previous policy; leave cancels pending startup. The flash
layout and format are unchanged. Radio initialization itself remains
synchronous; boot association timing needs physical qualification.
