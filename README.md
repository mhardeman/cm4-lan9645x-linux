# CM4 PoE8 kernel: changes relative to stock Raspberry Pi Linux

This README documents how this tree (`mdh-linux`, published as
`mhardeman/cm4-lan9645x-linux` on GitHub) differs from the stock Raspberry
Pi kernel (`raspberrypi/linux`, branch `rpi-6.18.y`), and why. It replaces
Raspberry Pi's GitHub landing `README.md`. The kernel's own introduction is
still in the plain-text `README` and in `Documentation/`.

| | |
|---|---|
| Target | Raspberry Pi CM4 on the custom "PoE8" carrier board |
| Switch | Microchip LAN9645x (e.g. LAN96459), managed over SPI |
| External PHY | Microchip LAN8814 quad PHY, QSGMII (rev D) |
| CPU conduit | BCM GENET (CM4 on-module PHY) → LAN9645x port |
| Base | `rpi-6.18.y` @ `33686318b4a9` (Linux 6.18.68). Previously on `5958a3136819` (Linux 6.18.67); originally developed on `16ae2649dcfa` (Linux 6.18.65) |
| Feature source | Microchip UNG BSP `bsp-6.18-2026.12` (Linux 6.18.51). Originally ported from `bsp-6.18-2026.09` (Linux 6.18.36) + 2 local pre-patches, both of which are in 2026.12 |
| Branch | `mdh-linux-6.18.68`. Tag: `poe8-6.18.68-v1` (rebase onto 6.18.68). The 6.18.67 series stays on `mdh-linux-6.18.67`, tags: `poe8-6.18.67-v13` (VCAP netlink, CBS, PTP and tc flower fixes), `poe8-6.18.67-v12` (switch setup and AFI fixes), `poe8-6.18.67-v11` (page register accessors), `poe8-6.18.67-v10` (LAN8814 fixes), `poe8-6.18.67-v9` (tag driver fixes), `poe8-6.18.67-v8` (MDIO controller fixes), `poe8-6.18.67-v7` (MFD SPI fixes), `poe8-6.18.67-v6` (shutdown teardown), `poe8-6.18.67-v5` (OIC interrupt fixes), `poe8-6.18.67-v4` (shared QSGMII link fixes), `poe8-6.18.67-v3` (BSP 2026.12), `poe8-6.18.67-v2` (BSP 2026.09), `poe8-6.18.65-v1` (the 6.18.65 series) |
| Kernel release | `6.18.68-ipifonypoe-v8` |
| Work done | 2026-11-30 to 2026-12-04; rebased onto 6.18.67 on 2026-12-08; updated to BSP 2026.12 on 2026-12-14/15; shared QSGMII link fixes, OIC interrupt fixes, shutdown teardown and MFD SPI fixes on 2026-12-15; MDIO controller and tag driver fixes on 2026-12-16; LAN8814 interrupt and work fixes on 2026-12-16; page register accessor fix, switch setup and AFI fixes, VCAP netlink, CBS, PTP and tc flower fixes on 2026-12-17; rebased onto 6.18.68 on 2026-12-17 |

Contents:

1. [Patch series](#1-patch-series)
2. [How the port was done](#2-how-the-port-was-done)
3. [Deliberate differences from the Microchip BSP](#3-deliberate-differences-from-the-microchip-bsp)
4. [What was not ported](#4-what-was-not-ported)
5. [Kernel configuration](#5-kernel-configuration)
6. [Device tree overlays and dtparams](#6-device-tree-overlays-and-dtparams)
7. [Modules and load order](#7-modules-and-load-order)
8. [Building](#8-building)
9. [Verification performed](#9-verification-performed)
10. [Known issues, caveats and TODO](#10-known-issues-caveats-and-todo)

---

## 1. Patch series

The patch files are kept next to this repo in
`cm4-poe8-linux/patches-6.18.68/`. They are the same as the commits on
`mdh-linux-6.18.68` after `33686318b4a9`. Patches 0001–0107 are the
same in content as in `cm4-poe8-linux/patches-6.18.67/`, the series on
6.18.67 (branch `mdh-linux-6.18.67`), which the `poe8-6.18.67-*` tags
below refer to. Each commit message names the
Microchip BSP commits it came from. The hardware-verified series on
6.18.65 is kept in `cm4-poe8-linux/patches-6.18.65/` and as the annotated
tag `poe8-6.18.65-v1`.

Patches 0001–0055 are the port of BSP 2026.09 (tag `poe8-6.18.67-v2` is
at 0053). Patches 0056–0074 update it to BSP 2026.12 (tag
`poe8-6.18.67-v3`); see
[the update table](#update-to-microchip-ung-bsp-202612) below. Some
earlier patches are reverted or partly replaced by the update, as their
rows note. Patches 0075–0077 stop one LAN8814 port from disturbing the
other three ([shared QSGMII link fixes](#shared-qsgmii-link-fixes); tag
`poe8-6.18.67-v4`). Patches 0078–0080 fix the LAN9645x interrupt
controller ([OIC interrupt fixes](#oic-interrupt-fixes); tag
`poe8-6.18.67-v5`). Patches 0081–0082 make system shutdown tear the
switch down fully ([shutdown teardown](#shutdown-teardown); tag
`poe8-6.18.67-v6`). Patches 0083–0087 fix the LAN9645x SPI
multi-function driver ([MFD SPI fixes](#mfd-spi-fixes); tag
`poe8-6.18.67-v7`). Patches 0088–0090 fix the MDIO controller driver
([MDIO controller fixes](#mdio-controller-fixes); tag
`poe8-6.18.67-v8`). Patches 0091–0093 harden the DSA tag driver
([tag driver fixes](#tag-driver-fixes); tag `poe8-6.18.67-v9`).
Patches 0094–0096 fix the LAN8814 interrupt handler and the LAN8814
workaround works ([LAN8814 fixes](#lan8814-fixes); tag
`poe8-6.18.67-v10`). Patches 0097–0098 make the extended page register
accessors return errors ([page register accessors](#page-register-accessors);
tag `poe8-6.18.67-v11`). Patches 0099–0101 fix the switch setup's error
handling and the AFI injection header ([switch setup and AFI
fixes](#switch-setup-and-afi-fixes); tag `poe8-6.18.67-v12`). Patches
0102–0107 harden the VCAP netlink interface and fix the CBS, PTP and tc
flower offloads ([VCAP netlink, CBS, PTP and tc flower
fixes](#vcap-netlink-cbs-ptp-and-tc-flower-fixes); tag
`poe8-6.18.67-v13`). Patch 0108 records the rebase onto 6.18.68
([6.18.68 rebase](#61868-rebase); tag `poe8-6.18.68-v1`).

### Pre-existing local change

| # | Patch | Notes |
|---|---|---|
| 0001 | net: bcmgenet: larger max MTU | Lets GENET carry DSA-tagged frames as the CPU conduit. |

### Networking core (needed by the LAN9645x offloads)

| # | Patch | Notes |
|---|---|---|
| 0002 | net: add skb redundancy info and `SCM_REDUNDANCY` | HSR/PRP metadata (port, path id, seq nr, LSDU size) in `skb_shared_info`; `SO_REDUNDANCY` socket option for e.g. ptp4l over HSR. Its number, 85, overlaps upstream's `SO_RIGHTS_NOTRUNC` since 6.18.66 (see section 10). |
| 0003 | net: bridge: mrp: extend MRP for hardware offload | Best-MAC, frame autogeneration helpers, interval-0 stop, port validation. |
| 0004 | net: hsr: switchdev node offload, HSR-SAN redbox offload, PTP | New `SWITCHDEV_OBJ_ID_NODE_HSR`, proxy nodes, hwtstamp on the HSR master, redundancy info propagation. |
| 0005 | net: switchdev: do not recurse into a DSA conduit | Uses a new `dsa_stubs` hook. |
| 0006 | net: sched: cls_matchall: flow actions on destroy/stats | |
| 0007 | net: phylink: add `phylink_init_eee()` | |
| 0008 | phy: add `phy_set_duplex()` | Generic PHY (SerDes) duplex op. |
| 0009 | net: dsa: core hooks for LAN9645x offloads | DCB PCP/DEI + PFC, mrouter/mc_disabled, HSR nodes and redundancy, full MRP ops, `port_rxtstamp_all`, matchall goto, flower chain templates. |

### LAN9645x and related drivers

| # | Patch | Module(s) |
|---|---|---|
| 0010 | net: dsa: tag_lan9645x | `tag_lan9645x` (DSA tag protocol `lan9645x`, id 30) |
| 0011 | net: microchip: VCAP extensions, AFI and MRP libraries | `VCAP`, `AFI`, `MCHP_MRP` (all built in) |
| 0012 | net: mdio: mscc-miim: clause 45 + optional bus reset | `mdio-mscc-miim` |
| 0013 | pinctrl: ocelot: LAN9645x/LAN969x support, SPI-regmap fixes | `pinctrl-ocelot` |
| 0014 | irqchip: LAN9645x outbound interrupt controller | `irq-lan9645x-oic` |
| 0015 | mfd: LAN9645x SPI multi-function driver | `lan9645x-spi` |
| 0016 | i2c: designware: LAN9645x I2C via parent regmap | `i2c-designware-platform` |
| 0017 | pinctrl: microchip-sgpio: LAN9645x support | `pinctrl-microchip-sgpio` |
| 0018 | phy: microchip: LAN9645x SerDes driver | `lan9645x_serdes` |
| 0019 | net: phy: micrel: LAN9645x internal PHY, LAN8814 fixes/PTP | `micrel` (built in) |
| 0020 | net: dsa: microchip: LAN9645x switch driver | `mchp-lan9645x` |
| 0025 | phy: microchip: lan9645x_serdes: add missing `MODULE_DEVICE_TABLE` | Fixes a BSP bug: without it the SerDes module is never autoloaded. |
| 0027 | net: dsa: lan9645x: fix use-after-free on teardown and system shutdown | Fixes BSP bugs found on hardware: the frame-preemption work was never stopped, and on reboot/poweroff `spi-bcm2835`'s shutdown removes the switch without `.teardown`. **Reverted by 0057:** BSP 2026.12 rewrote the teardown; the shutdown half is redone as 0068. |
| 0033 | net: dsa: lan9645x: add `microchip,led-single-mode` | New port property for CuPHY single-LED mode, plus range checks on `microchip,led-drive-mode`. See section 3. |
| 0035 | net: phy: micrel: LAN8814 `microchip,led-enhanced-modes` | New PHY property: extended LED mode with a chosen Enhanced Mode per LED (EP5.0/EP5.1, AN4284). |
| 0039 | mfd: lan9645x-spi: remove the debugfs directory on unbind | Fixes a BSP bug found on hardware: `/sys/kernel/debug/lan9645x` (the `mem` register file) stayed behind after the driver was removed, so the next probe could not create it. **Reverted by 0056:** BSP 2026.12 removes the directory itself (and renames it `lan9645x-<spi device>`); keeping both would free the dentry twice. |
| 0040 | net: phy: micrel: lan8814: unregister the PTP clock on remove | Fixes a bug found on hardware: the LAN8814 package PHC (`/dev/ptpN`) was never unregistered, so it outlived the PHYs. Also stops the BSP's autoneg-restart work on remove. Applies to LAN8842 too. |
| 0041 | net: dsa: lan9645x: drop the leaked port node references | Fixes a BSP bug found on hardware: every port node was pinned by an unused `fwnode_handle_get()`, so each overlay removal logged nine "expected refcount 1 instead of 2" errors and leaked the nodes. |
| 0042 | irqchip: lan9645x-oic: dispose of the IRQ mappings on unbind | Fixes a BSP bug found on hardware: each unbind left the domain's Linux IRQ numbers allocated (8 after the first removal, 3 after each later one). Its `disable_irq()` of the host interrupt was replaced in 0078. |
| 0044 | net: dsa: lan9645x: wait for the devlink release before overlay teardown | Fixes a race found on hardware: DSA's devlink instance dropped its reference on the switch device from an RCU work, sometimes after the overlay had been destroyed. That logged "expected refcount 1 instead of 2 ... ethernet-switch@1" and then a use-after-free (`refcount_t` and `kobject_get` warnings) in `devlink_release` (3 of 43 removals). Adds `devlink_release_barrier()` to the devlink core (release works move from `system_percpu_wq` to their own workqueue) and calls it in `lan9645x_remove()`. |
| 0046 | net: dsa: lan9645x: free the MDB and FDB entries on teardown | Fixes a BSP leak found on hardware: DSA drops the CPU port's host multicast entries ("Cleaning up multicast address") without calling `.port_mdb_del`, and the driver's teardown only destroyed its mutexes, so four 64-byte MDB entries leaked per overlay removal. Teardown now frees the MDB, PGID and FDB entry lists. The FDB half was dropped in 0066: BSP 2026.12 removed that list. |
| 0050 | net: dsa: lan9645x: expose the die temperature through hwmon | hwmon device `lan9645x` (`temp1_input`) from the CHIP_TOP PVT sensor. See section 7. |
| 0051 | net: phy: micrel: lan8814: expose the die temperature through hwmon | One hwmon device `lan8814` per LAN8814 package (`temp1_input`) from the extended page 4 PVT sensor. See section 7. |

DT binding documentation for each new or changed driver is in the same
patch as the driver (`Documentation/devicetree/bindings/...`).

### Board support (written locally)

| # | Patch | Notes |
|---|---|---|
| 0021 | overlays: `cm4-poe8-lan9645x` | Initial template overlay with assumed wiring. Replaced by 0028. |
| 0022 | arm64: configs: `poe8_lan9645x.config` | Config fragment applied on top of `bcm2711_defconfig`. See section 5. |
| 0023 | ARM: dts: bcm2711-rpi-ds: `sd_ddr_3v3` dtparam | Lets `config.txt` remove `mmc-ddr-3_3v` from emmc2. |
| 0024 | overlays: `cm4-emmc2-hs200` | emmc2 as in upstream `bcm2711-rpi-cm4-io`: 8-bit, 1.8V, HS200. |
| 0028 | overlays: replace `cm4-poe8-lan9645x` with `mdh-cm4-net-lan9645x` | The board's actual overlay (mdh-cm4-switch-poe-3 Rev 3.00), loaded at run time by the poe8 daemon. See section 6. |
| 0030 | ARM: dts: add `bcm2711-rpi-cm4-poe8` | Stock CM4 DT without the SPI0 controller, for the run-time SPI0 overlay. See section 6. |
| 0031 | overlays: `mdh-cm4-net-lan9645x`: create the SPI0 controller | The overlay creates the whole SPI0 controller (replacing `spi0-1cs`), so it changes no base-tree property and logs no memory-leak warnings. |
| 0032 | overlays: `mdh-cm4-net-lan9645x`: mux unused `phy_led` pins to GPIO | Every `phy_led`-capable pin not wired to an LED is set to a GPIO input, so no CuPHY LED signal reaches an unused pin. |
| 0034 | overlays: `mdh-cm4-net-lan9645x`: push-pull, single-LED mode on RJ1–RJ4 | Ports 1–4 get `microchip,led-drive-mode = <n 3>` and `microchip,led-single-mode` (needs 0033). |
| 0036 | overlays: `mdh-cm4-net-lan9645x`: link/activity LEDs on RJ5–RJ8 | The four LAN8814 PHY nodes get `microchip,led-enhanced-modes = <0 0>` (needs 0035). |
| 0043 | overlays: `mdh-cm4-net-lan9645x`: order MIIM1 after the OIC | `mdio@40bc` gets its MIIM1 interrupt, so fw_devlink holds the bus back until the interrupt controller is bound. Without it the CuPHYs fall back to polling after every run-time reload. |

### Update to Microchip UNG BSP 2026.12

Brings the series from BSP `bsp-6.18-2026.09` to `bsp-6.18-2026.12`. See
section 2 for how it was done. 0058–0066 take the BSP changes and amend
the patch named in brackets; 0067–0073 are local fixes.

| # | Patch | Notes |
|---|---|---|
| 0056 | Revert 0039 (MFD debugfs removal) | Replaced by the BSP's own fix in 0064. |
| 0057 | Revert 0027 (teardown and shutdown fix) | Teardown half replaced by the BSP rewrite in 0066; shutdown half redone as 0068. |
| 0058 | net: hsr (0004) | RX timestamp and leg passed on to the HSR master; PTP peer delay messages not forwarded around the ring; hwtstamp configuration taken from the first slave only. |
| 0059 | net: dsa core hooks (0009) | RX PTP classification skipped when timestamping is off; `port_xmit_redundancy_src()` becomes `port_xmit_redundancy_ports()` (HSR shadow ports removed). |
| 0060 | net: dsa: tag_lan9645x (0010) | VLAN handling on xmit and rcv, QoS class queueing, directed HSR by port mask, TX timestamp IDs in the skb control block. |
| 0061 | net: microchip: VCAP, AFI and MRP libraries (0011) | VCAP callbacks lose their `net_device`, grow-on-demand and per-instance netlink platforms. New built-in libraries `MCHP_QOS_NL` (the shared QoS/FP/FRER netlink family) and `MCHP_MACT_DEBUGFS` (raw MAC table access). |
| 0062 | pinctrl: ocelot (0013) | regmap-irq chip on sleeping buses. No effect on the PoE8: the overlay gives the pinctrl node no interrupts. |
| 0063 | irqchip: lan9645x-oic (0014) | Host interrupt requested `IRQF_SHARED`. 0042 is kept. |
| 0064 | mfd: lan9645x-spi (0015) | Per-instance debugfs directory `lan9645x-<spi device>` (`lan9645x-spi7.0` here), removed on unbind. |
| 0065 | net: phy: micrel (0019) | CuPHY statistics, loopback and cable test. LAN8814: LP-variant detection, and a new write of EP28.4 `ANALOG_CONTROL_4` = 0x81e0 on non-LP parts such as the PoE8's. 0035, 0040 and 0051 are kept. |
| 0066 | net: dsa: microchip: LAN9645x switch driver (0020) | 95 BSP commits: teardown rewrite, PTP and TAS fixes, some 20 tc flower/VCAP fixes, HSR shadow ports removed, frame preemption and FRER moved to `MCHP_QOS_NL`, devlink shared buffers and regions, per-instance resource names, CuPHYs of unused ports held in coma mode. 0033, 0041, 0044, 0050 and the MDB half of 0046 are kept. |
| 0067 | net: dsa: lan9645x: do not hold the CuPHY of a CPU or DSA port in coma mode | Fixes the BSP's coma-mode change, which held the PoE8's CPU port CuPHY in coma mode and so kept the conduit link down. |
| 0068 | net: dsa: lan9645x: stop the switch's async work at system shutdown | The shutdown half of 0027 on the new driver: processes the deferred switchdev work and stops the IRQs, works and PTP before devres frees the switch. Replaced by 0081. |
| 0069 | net: lan966x, sparx5: follow the 2026.12 VCAP library API | Client side of the VCAP API change for the upstream lan966x/sparx5 drivers in this tree, which otherwise no longer compile (they are not in the PoE8 config). |
| 0070 | net: phy: micrel: lan9645x: wait before the first cable test pair | Fixes the BSP's new CuPHY cable test, which reported pair A OK whatever was connected (section 9). |
| 0071 | net: phy: micrel: lan8814: clamp a negative cable fault distance | A fault at the connector was reported some 42949672 m away. Upstream bug, also on LAN8814. |
| 0072 | net: phy: micrel: lan8814: wait before the first cable test pair too | The LAN8814 has the same race, and measured a wrong distance on pair A. |
| 0073 | net: dsa: lan9645x: silence a `-Woverflow` warning in the HSR PTP rule | `BIT_U32()` for a u32 mask; the generated code is identical. |
| 0074 | README.md: record the BSP 2026.12 update | This documentation. |

### Shared QSGMII link fixes

RJ5–RJ8 (`lan5`–`lan8`) are the four ports of the LAN8814, joined to the
switch by one QSGMII link on SerDes 0. Two places reset the whole link
for work on a single port. Both date from the original port (v1), not
from BSP 2026.12. Section 9 has the bench results.

| # | Patch | Notes |
|---|---|---|
| 0075 | net: phy: micrel: lan8814: do the QSGMII soft reset once per package again | 0019 took the BSP's LAN8814 code, which lacks upstream `e027c218c482` (in 6.18.35). So every LAN8814 `config_init` reset the package's QSGMII interface (EP4.67): four times at each switch probe, and again on a PHY reset, resume or failed cable test. Restores upstream's `probe_once`/`init_once` split. |
| 0076 | phy: microchip: lan9645x_serdes: keep a shared QSGMII serdes running | Bringing up any of `lan5`–`lan8` re-ran the full SerDes 0 setup, which holds RX and TX in reset for 1–2 ms. The other three lanes lost sync. The setup is now skipped while another enabled port uses the serdes. |
| 0077 | README.md: record the shared QSGMII link fixes | This documentation. |

### OIC interrupt fixes

The OIC (`irq-lan9645x-oic`, 0014) collects the switch's interrupt
sources and drives one host line, CM4 GPIO 21, active low. On the PoE8
its users are the five CuPHYs (link interrupts for the CPU port and
`lan1`–`lan4`) and the switch's PTP, PTP-ext and ANA interrupts. Both
bugs fixed here come from the BSP. Section 9 has the bench results.

| # | Patch | Notes |
|---|---|---|
| 0078 | irqchip: lan9645x-oic: never re-enable a disabled source | The IRQ thread re-enabled every source it had handled, even one disabled meanwhile (by `free_irq()`, `disable_irq()`, or the core's spurious-interrupt detector, which masks a nested IRQ without a bus sync). If that source was still mapped to the host line, which the bus sync left so when it disabled a bank's last source, its next assertion stormed GPIO 21 until the core disabled it, and with it every switch interrupt. Now the thread re-enables only unmasked sources, under the bus lock. The bus sync always writes the destination map, and clears sticky bits only for newly unmasked sources. The host interrupt is requested in probe after the mapping-disposal action, so devm frees it first; 0042's unbalanced `disable_irq()` goes. |
| 0079 | irqchip: lan9645x-oic: fix the drive mode bit and check the DT values | `EXT_DST_INTR_DRV` has one bit per external output, but the driver wrote `microchip,drv_mode` into it as is, which set output 0's bit whatever `microchip,dst_target` chose. Also rejects a `dst_target` above 5, drops a zeroed extra entry in the source table, and refuses to map a hwirq with no source. On the PoE8 (output 0, always driven) the register value is unchanged. |
| 0080 | README.md: record the OIC interrupt fixes | This documentation. |

### Shutdown teardown

`spi-bcm2835` uses its remove function as `.shutdown`, so at reboot or
poweroff it unbinds the LAN9645x and its child devices right after the
switch's own `.shutdown`. The BSP's `.shutdown` calls only
`dsa_switch_shutdown()`, so `.teardown` never runs and devres frees the
switch while parts of it are still live. 0068 stopped the driver's own
IRQs, works and PHCs first. Section 9 has the bench results.

| # | Patch | Notes |
|---|---|---|
| 0081 | net: dsa: lan9645x: tear the switch down fully at system shutdown | `.shutdown` now runs the remove path (`dsa_unregister_switch()`, as at every overlay removal), which DSA allows in place of `dsa_switch_shutdown()`. That stops and disconnects every port's phylink, including the CPU port's, which nothing stopped before: a CuPHY 0 link interrupt late in shutdown could reach freed switch state, or `phy_interrupt()` with a NULL driver. It also frees the PHY interrupts before the OIC unbinds; until now every reboot logged five `remove_proc_entry` warnings for them. 0068's list of works to stop goes. |
| 0082 | README.md: record the shutdown teardown | This documentation. |

### MFD SPI fixes

The MFD (`lan9645x-spi`, 0015, updated by 0064) owns the SPI device:
it sets up the chip's serial interface, resets the switch core, gives
each child a regmap over its own SPI regmap bus, and has a debugfs file
for raw register access. All four bugs fixed here come from the BSP, and
none was seen on the PoE8. Section 9 has the review they came from.

| # | Patch | Notes |
|---|---|---|
| 0083 | mfd: lan9645x-spi: read through a DMA-safe buffer and bound the padding | Reads went through a 22-byte stack buffer used as both TX and RX: not DMA-safe (spi-bcm2835 never uses DMA for transfers this short), uninitialised stack bytes clocked out on MOSI, and overrun when `spi-max-frequency` above 59.25 MHz needs more than 15 padding bytes. Now `spi_write_then_read()`, and probe refuses a clock that needs more than 15. |
| 0084 | mfd: lan9645x-spi: make interface setup and reset polling robust | A latched sticky `IF_CFGSTAT.IF_STAT` failed the padding check with -ENODEV before the chip reset that would clear it; now cleared on write and only `IF_CFG` compared, with a warning if it latches again. The switch-core reset poll tested `BIT(1)`, which reads as `BIT(25)` while the interface is back in big-endian order; now it waits for the register to read 0. |
| 0085 | mfd: lan9645x-spi: fix the debugfs register file | `-EFAULT` on a failed copy (a positive count was returned as success), copy only the 4 bytes used instead of `memdup_user()` of any size, and mode 0600 instead of 0666. |
| 0086 | mfd: lan9645x-spi: match the SGPIO node at its register address | The SGPIO cell's `of_reg` was 0x40d4, inside the second MIIM block; the SIO registers, its resource and the binding's unit address are at 0x40e0. The PoE8 has no SGPIO node. |
| 0087 | README.md: record the MFD SPI fixes | This documentation. |

### MDIO controller fixes

The LAN9645x's two MIIM controllers (`mdio-mscc-miim`, clause 45 support
added by 0012) run the MDIO buses of the LAN8814 (MIIM0) and the CuPHYs
(MIIM1). Each has a command slot of depth one. The PoE8 issues only
clause 22 frames on both buses, so the clause 45 bugs fixed here cannot
occur on it in normal use. Section 9 has the review they came from.

| # | Patch | Notes |
|---|---|---|
| 0088 | net: mdio: mscc-miim: sequence commands on the one-entry command slot | 0012's clause 45 accesses queued the data command right after the address command, without waiting for the slot (`MIIM_STAT_OPR_PEND`) to empty, and every access rewrote the start-of-frame field of `MII_CFG`, possibly while a frame was on the wire, and without `mii_status_offset` (wrong register on Seville). Now the driver waits for the slot before each command, keeps the last start-of-frame value and writes `MII_CFG` only when the clause changes and the controller is idle, and ends a read only when both `BUSY` and `OPR_PEND` are clear. Clause 22 accesses lose one register read each. |
| 0089 | net: mdio: mscc-miim: do not take a failed status read as ready | The wait helpers read the status into a `u32`, so an error such as -EIO passed for "ready". Now an error ends the wait and is returned. Also gives `mscc_readx_poll_timeout()` its missing `else`. Both bugs are upstream. |
| 0090 | README.md: record the MDIO controller fixes | This documentation. |

### Tag driver fixes

The tag driver (`tag_lan9645x`, with its transmit VLAN helper in
`include/linux/dsa/lan9645x.h`) adds the IFH to frames sent to the
switch and removes the long prefix and IFH from frames received from
it. Neither bug fixed here can occur on the PoE8. Section 9 has the
review they came from.

| # | Patch | Notes |
|---|---|---|
| 0091 | net: dsa: tag_lan9645x: fix VLAN tag handling on transmit | An offloaded VLAN tag was pushed into the frame with `__vlan_hwaccel_push_inside()`, which frees the skb on failure, and `dsa_user_xmit()` then freed it again; now `__vlan_insert_tag()`, which does not. A frame with EtherType 0x8100 but shorter than 18 bytes had stale memory taken as its VLAN ID; it is now dropped. The first path needs a conduit with VLAN TX offload, which bcmgenet does not offer; the second a malformed frame from a raw socket. |
| 0092 | net: dsa: tag_lan9645x: check the receive headers are present | One `pskb_may_pull()` before the up to 66 bytes of prefix, IFH, tag gap and Ethernet header are read and pulled, with the checksum pointer taken after it; and a length check before the PRP trailer trim. |
| 0093 | README.md: record the tag driver fixes | This documentation. |

### LAN8814 fixes

The LAN8814 interrupt handler is upstream code, unchanged in BSP
2026.12. On the PoE8 it runs on every LAN8814 interrupt, for lan5–lan8,
all four on CM4 GPIO25. The autoneg and forced-speed works are BSP
errata workarounds; the autoneg work runs once a second on lan5–lan8,
the forced-speed work only on a port forced to 100 Mbps. Section 9 has
the reviews these came from.

| # | Patch | Notes |
|---|---|---|
| 0094 | net: phy: micrel: lan8814: stop the interrupt loops on a read error | The handler read `PTP_TSU_INT_STS` until it was zero, and a failed MDIO read (negative) never is; the timestamp FIFO loops kept their count read in a `u32`, where an error reads as 15. A read error now ends each loop: in the handler with `phy_error()`, as for its first status read. A failed `PTP_GPIO_CAP_STS` read is no longer taken as a capture. Also the identical LAN8842 handler. |
| 0095 | net: phy: micrel: lan8814: lock the autoneg and forced-speed works | Both works ran without `phydev->lock`: the autoneg work called `genphy_config_aneg()` unlocked, and during a cable test, which disables autoneg, could enable it again mid-measurement. They now take the lock with `mutex_trylock()` (a blocking lock would deadlock against `cancel_delayed_work_sync()` under the lock), act only in `PHY_NOLINK`, and check every read; the forced-speed work no longer stops for good after a read error. |
| 0096 | README.md: record the LAN8814 fixes | This documentation. |

### Page register accessors

`lanphy_read_page_reg()`, `lanphy_write_page_reg()` and
`lanphy_modify_page_reg()` are upstream code, used by the LAN8814 (lan5–lan8)
and LAN9645x internal PHY (lan1–lan4) drivers for every extended page
register. Section 9 has the review this came from.

| # | Patch | Notes |
|---|---|---|
| 0097 | net: phy: micrel: return errors from the extended page accessors | `lanphy_write_page_reg()` kept the write's result in its `u16` argument, so a failed write returned a positive value (65531 for `-EIO`) and every `ret < 0` check on it passed, e.g. in `lan9645x_config_init()`; `lan8814_get_sqi()` reported an SQI of 65531. The three writes that select the register were unchecked in all three accessors, so after one failed a read could return another register's value. A helper now selects the register and returns the first error, the data access is skipped after one, and errors come back negative. Also upstream. |
| 0098 | README.md: record the page register accessor fix | This documentation. |

### Switch setup and AFI fixes

Both in the BSP's LAN9645x switch driver. The setup runs on every probe of
the switch, at each overlay load on the PoE8; the AFI (automatic frame
injector) is used by MRP and by Microchip's AFI netlink interface, neither
of which the PoE8 uses. Section 9 has the review these came from.

| # | Patch | Notes |
|---|---|---|
| 0099 | net: dsa: lan9645x: fix error handling in the switch setup | The port number check allowed one past the end of `ports[]` (the DSA core rejects such a port first); the "too many ports" path leaked a node reference; a timeout of the switch RAM initialisation was logged and setup carried on; and `-EPROBE_DEFER` from the ptp, ptp-ext or ana interrupt lookup was taken as "no interrupt", leaving PTP and the analyser interrupts off. Setup now fails or defers instead. The delay parser's ignored result is left as is: it treats every port child node as a delay entry, so failing would break ports with a `fixed-link` node. |
| 0100 | net: dsa: lan9645x: give AFI frames a destination port set | The frames sent for the AFI to capture had the port number in the injection header's DSTS field, which holds a port set. No effect on the hardware, which ignores DSTS for these frames, but now as defined and as in lan966x. |
| 0101 | README.md: record the switch setup and AFI fixes | This documentation. |

### VCAP netlink, CBS, PTP and tc flower fixes

In the BSP's VCAP library and its netlink interface, and in the LAN9645x
switch driver. Of these, only the VCAP netlink interface is reachable on
the PoE8 as configured: it is registered at every probe (root only). The
others need a cbs qdisc, hardware timestamping or tc flower filters on a
switch port, none of which the PoE8 sets up. Section 9 has the review
these came from.

| # | Patch | Notes |
|---|---|---|
| 0102 | net: microchip: vcap: harden the VCAP netlink interface | A key or action value attribute had no length limit and was copied at its own length into a 32 or 16 byte union on the stack: a stack overflow. The VCAP type indexed a 5 entry array unchecked. An unknown rule id passed `ERR_PTR(-ENOENT)` on; three commands leaked the rule copy; message build failures were ignored; the platform list was changed without RTNL, which its readers hold. In the library: the decode error path leaked the rule, and the unused-address test could never match (wrong mask stream, and a zero mask for 96 bit VCAPs). |
| 0103 | net: dsa: lan9645x: check the CBS offload parameters | A send slope of 0 divided by zero, and the burst was computed in 32 bits, wrapping for a credit range above about 2 kB at 1 Gbit/s. Bad parameters are now refused, as in lan966x, and the burst computed in 64 bits and range checked. |
| 0104 | net: dsa: lan9645x: fix PTP timestamping flaws | The two-step FIFO handler did not advance past an entry it skipped, so it re-read it until its budget ran out and TX timestamps stopped; the FIFO's TX port indexed `ports[]` unchecked; stamps in the last 16 ns of a second came out a second early; the RX worker read the PHC per frame with an unbounded queue (now once per batch, at most 128 queued); `HWTSTAMP_FILTER_ALL` was reported for every filter (now the PTP event filter actually trapped; ALL and NTP_ALL refused); the PHC was registered before its fields were set; the debug log could dereference NULL for short or non-PTP frames. |
| 0105 | net: dsa: lan9645x: fix tc flower error paths | A refused mirred action (mirror already towards another port) dropped another rule's mirror reference, and could free it in use; a failed template passed an error pointer to `vcap_free_rule()`; every ES0 filter delete leaked a rule copy; a failed multi-rule filter left its other rules in the VCAP while freeing their resources. |
| 0106 | net: dsa: lan9645x: fix VCAP keyset restore and chain ranges | Destroying an IS2 chain template rewrote the whole `ANA_VCAP_S2_CFG`, undoing the other lookup's changes; now only the template's lookup is restored. The last chain of IS1 lookup 2 and IS2 lookup 1 mapped to lookup 0. The MRP DMAC rule's errors were dropped. |
| 0107 | README.md: record the VCAP netlink, CBS, PTP and tc flower fixes | This documentation. |

### 6.18.68 rebase

The series rebased onto `rpi-6.18.y` `33686318b4a9` (6.18.68) with no
change to any patch; section 2 has the details.

| # | Patch | Notes |
|---|---|---|
| 0108 | README.md: record the rebase onto 6.18.68 | This documentation. |

### Microchip pre-patches (already in the BSP tree used as the source)

Both are part of BSP 2026.12 itself.

* *mdhardeman patch for cpu port queue lockup*: fixes a switch lockup
  when the CPU conduit port goes down with a frame queued towards the CPU.
  It is included in 0020. BSP 2026.12 carries it as `cd079d216751`.
* *Fixed data pointer increment in micrel phy lanphy_write_reg_data*:
  6.18.y stable already has the identical fix (`9447ddd8b924`). The two
  merged into a single `data++`, verified, in 0019. BSP 2026.12 carries
  it as `b5a18464d206`.

## 2. How the port was done

* `bsp-6.18-2026.09` is based on Linux 6.18.36, and `rpi-6.18.y` (6.18.65)
  contains 6.18.36. So the Microchip changes were taken as
  `git diff v6.18.36-merge..bsp` per file group, using merge base
  `275d294b2b24`. They were applied with `git apply -3`, so the
  6.18.37–6.18.65 stable fixes in the same files were kept.
* Patches are grouped by subsystem, not as the BSP's ~460 individual
  commits. Each commit message lists the BSP commits it was built from.
* Only what LAN9645x needs (or what is LAN9645x-specific) was taken. Core
  networking changes were selected by checking which new symbols the
  LAN9645x driver and tag driver actually use.
* Conflicts resolved during the port:
  * `include/linux/if_bridge.h`: stable turned the bridge flags into an
    enum. The MRP prototypes were inserted ahead of it.
  * `vcap_api.c`: stable 6.18.y carries "net: microchip: vcap: fix races
    on the shared Super VCAP block" (upstream `d7a8d500d7e4`). It replaces
    the per-instance `admin->lock` with one `vcap_control` lock behind
    `vcap_lock()`/`vcap_unlock()`. All new BSP VCAP code and the LAN9645x
    VCAP glue were converted to that scheme (`admin->vctrl` back-pointer,
    `mutex_init(&ctrl->lock)`). The resulting code was checked for nested
    locking; there is none.

### Rebase onto 6.18.67 (2026-12-08)

The series was rebased from `16ae2649dcfa` (6.18.65) onto `rpi-6.18.y`
`5958a3136819` (6.18.67, 1,716 upstream commits). Fifteen upstream
commits touched files the series changes (GENET, `skbuff.h`, `sock.h`,
`sock.c`, `af_packet.c`, the socket UAPI header, irqchip Kconfig, and
the overlay Makefile and README). All but one merged automatically. The
one conflict was in `include/uapi/asm-generic/socket.h`: stable 6.18.66
added `SO_RIGHTS_NOTRUNC` = 85, the number Microchip's `SO_REDUNDANCY` /
`SCM_REDUNDANCY` uses. Both are kept (see section 10). `git range-diff`
shows the other 46 patches unchanged in content. Only 0002 changed: the
resolution and its commit message. No patch became empty.

### Update to BSP 2026.12 (2026-12-14)

BSP `bsp-6.18-2026.12` moves the BSP base from Linux 6.18.36 to 6.18.51.
Of its 5,371 new commits, 5,093 are 6.18.37–6.18.51 stable, which 6.18.67
already contains. 273 are Microchip's; 125 of those touch what this
series ports, and the rest are lan966x, sparx5, lan969x, ocelot, macb,
AT91 and EVB DTs.

* The update is a set of commits on top of the 2026.09 series, not a new
  port, so the hardware-verified history stays intact.
* The BSP changes were applied per file with a 3-way merge
  (`git merge-file`: ours = this tree, base = BSP 2026.09 with both
  pre-patches, theirs = BSP 2026.12). That has the same effect as the
  original `git apply -3`: stable fixes and local patches in the same
  files are kept. They are grouped by subsystem like 0004–0020, and each
  commit lists its BSP commits.
* Superseded by the BSP and reverted: 0039, and the teardown half of 0027.
  Merging 0039 with the BSP's own fix was textually clean but would have
  freed the debugfs dentry twice.
* Still needed, and kept: 0025, 0033, 0035, 0040–0042, 0044, the MDB half
  of 0046, 0050, 0051, and the shutdown half of 0027 (redone as 0068).
* Conflicts resolved:
  * `lan9645x_main.c`: all from 0027 and 0044, resolved toward the BSP's
    teardown. `lan9645x_remove()` keeps both the BSP's
    `lan9645x_stats_free()` and 0044's `devlink_release_barrier()`.
  * `lan9645x_mac.c`: the BSP version is taken. It removed the static
    FDB entry list that half of 0046 freed.
  * LAN9645x `Kconfig`/`Makefile`: this tree's `depends on` and hwmon
    lines are kept next to the BSP's new `select`s and objects.
  * `vcap_api.c`: one hunk; the BSP's version is taken. The BSP now uses
    the same single `vcap_control` lock as this tree.
* Not taken, as before: the `LAN966X_SWITCH_APPL` Makefile hook, and the
  BSP's lan966x/sparx5 driver changes. This tree keeps the upstream
  lan966x/sparx5 drivers and gives them only the VCAP API change (0069).

### Rebase onto 6.18.68 (2026-12-17)

The series was rebased from `5958a3136819` (6.18.67) onto `rpi-6.18.y`
`33686318b4a9` (6.18.68, 606 upstream commits) on a new branch,
`mdh-linux-6.18.68`; `mdh-linux-6.18.67` and its tags are left as they
were. Six upstream commits touched files the series changes: two in
`sock.h`/`sock.c` (`sk_clone()`, `sk_peer_lock` in cloned sockets,
`SO_PEERPIDFD`, the refcount upgrade helper), an i2c-designware suspend
fix, and an overlay in the overlay Makefile and README. None of them
meets the series' changes there (the `SCM_REDUNDANCY` cookie and
control messages, the parent regmap of the i2c controller), and all
merged automatically. `git range-diff` shows all 107 patches unchanged
in content. `poe8_lan9645x.config` on the new `bcm2711_defconfig` gives
the same `.config` as before.

## 3. Deliberate differences from the Microchip BSP

| Area | BSP | This tree | Reason |
|---|---|---|---|
| `skbuff.h`/`skbuff.c` | Carries an old "`skb_shinfo()->free`" patch | Not ported | Its rebase onto 6.18 undoes upstream's `skb_data_unref()` logic in `skb_release_data()`. Only the redundancy-info parts were taken. |
| switchdev | Adds `SWITCHDEV_PORT_ATTR_GET` + `switchdev_*attr_get*()` | Not ported | Only used by bridge CFM (not ported). |
| VCAP locking | per-instance `admin->lock` (2026.09) | stable's single `vctrl->lock` | Matches the 6.18.65 VCAP library. BSP 2026.12 made the same change, so the two now agree. |
| `MCHP_MRP` Kconfig | no dependencies | `depends on BRIDGE=y \|\| BRIDGE=n`, `select AFI` | A built-in MRP library calls into the bridge and AFI. |
| `NET_DSA_MICROCHIP_LAN9645X` | | `+ depends on BRIDGE=y \|\| BRIDGE=n`, `HSR \|\| HSR=n` | Avoids link failures (it selects built-in MRP and calls exported HSR functions). |
| `NET_DSA_TAG_LAN9645X` | | `+ depends on BRIDGE \|\| BRIDGE=n`, `HSR \|\| HSR=n` | The tag driver calls into bridge and HSR. |
| `tag_lan9645x` | no `MODULE_DESCRIPTION` | added | modpost warning. |
| `lan9645x_serdes` | no `MODULE_DEVICE_TABLE` | added (0025) | Module was never autoloaded. |
| ethernet/microchip Makefile | `LAN966X_SWITCH_APPL` hook | dropped | Not relevant. |
| irqchip / MFD Kconfig, Makefile | spaces in `select`s, no EOF newline | tidied | |
| `drivers/phy/microchip/Makefile` | `:=` for each driver | `+=` | Lets more than one Microchip SerDes driver be enabled (the BSP already fixed this; kept). |
| LAN8814 QSGMII soft reset | in every `config_init` | once per package, in the first `config_init` (0075) | As upstream `e027c218c482`. The reset is package-wide and interrupts the other three ports. |
| `lan9645x_serdes` QSGMII setup | full setup, with RX/TX reset, each time a QSGMII port comes up | skipped while another enabled port uses the serdes (0076) | The reset drops sync on all four lanes. |
| OIC re-enable after handling | every handled source re-enabled | only sources still unmasked, under the bus lock (0078) | A disabled source enabled in hardware stormed the host line. |
| OIC destination map | not written when a bank has no enabled source; sticky bits of all enabled sources cleared at every bus sync | always written with exactly the enabled sources; sticky bits cleared only for newly unmasked sources (0078) | The stale map let a stray enable assert the host line. |
| OIC host interrupt | requested in the domain's `init` callback | requested last in probe, freed first on unbind (0078) | Removes the need for 0042's unbalanced `disable_irq()`. |
| OIC drive mode | `microchip,drv_mode` written to `EXT_DST_INTR_DRV` as is | sets or clears the bit of the chosen output (0079) | The register has one bit per external output. |
| CuPHY LED blink mode | `CUPHY_LED_CFG.LED_BLINK_MODE` never written (reset value 0, tri-color mode) | port property `microchip,led-single-mode` sets it to 2, single LED mode (0033) | Boards with one LED per jack: tri-color mode spreads link speed across two LEDs. |
| LAN8814 LED configuration | only `micrel,led-mode` (EP5.0 bit 6) | `microchip,led-enhanced-modes = <led1 led2>` also selects each LED's Enhanced Mode in EP5.1 (0035) | The board needs link/activity on one pin, which the strap modes do not give. |
| `microchip,led-drive-mode` | CuPHY index and drive value used unchecked | index ≥ 5 or reserved drive value 2 is rejected with a warning (0033) | A bad index wrote to the wrong register. |
| CuPHY coma mode | CuPHY held in coma mode for any port that is not a user port, or not in `gmii` mode | only for an unused port, or one not in `gmii` mode (0067) | The PoE8's CPU port runs over CuPHY 0; in coma mode the conduit never links. |
| System shutdown | `.shutdown` only frees the stats and calls `dsa_switch_shutdown()` | full teardown, as on unbind: `.shutdown` runs `.remove` (0081; replaces 0068) | `spi-bcm2835` removes the switch at shutdown without `.teardown`; works, the CPU port's phylink and the PHY interrupts then ran on, or pointed at, freed state. |
| MFD SPI reads | 22-byte stack buffer for TX and RX; padding count not bounded | `spi_write_then_read()`; probe fails above 15 padding bytes (0083) | Stack buffers are not DMA-safe, leaked stack bytes on MOSI, and overran above 59.25 MHz. |
| MFD interface setup | padding written alone and the whole `IF_CFGSTAT` compared; reset poll tests `SOFT_SWC_RST` | `IF_STAT` cleared and only `IF_CFG` compared; reset poll waits for 0 (0084) | A latched `IF_STAT` failed probe; the reset bit reads byte-swapped during the reset. |
| MFD debugfs `mem` | mode 0666; failed copies returned as counts; whole write buffer duplicated | mode 0600, `-EFAULT`, 4-byte copy (0085) | |
| SGPIO cell `of_reg` | 0x40d4 | 0x40e0 (0086) | The SIO registers start at 0x40e0. |
| MIIM command sequencing | clause 45 data command written straight after the address command; `MII_CFG` start-of-frame rewritten on every access, without `mii_status_offset` | each command waits for the one-entry slot; start-of-frame kept in software and written only on a clause change, when idle, at the right offset (0088) | The slot holds one command, and the field forms the ST bits of each frame. |
| MIIM status waits | a failed status read could pass for ready | the error ends the wait (0089) | Also upstream. |
| Tagger VLAN push on transmit | `__vlan_hwaccel_push_inside()`, which frees on failure | `__vlan_insert_tag()` (0091) | DSA frees the skb when `.xmit` returns NULL. |
| Tagger header checks | none before `vlan_remove_tag()` or the receive pulls | `pskb_may_pull()` for the VLAN header and for the 66 bytes pulled on receive (0091, 0092) | Malformed frames read stale memory, or `skb_pull()`'s NULL. |
| LAN8814/LAN8842 interrupt loops | a failed MDIO read never ends them | the error ends them; `phy_error()` in the handler (0094) | Also upstream. |
| LAN8814 autoneg and forced-speed works | unlocked; run in any PHY state, including a cable test; reads unchecked or ending the work | `mutex_trylock()` of `phydev->lock`, only in `PHY_NOLINK`, reads checked (0095) | The autoneg "kick" (`genphy_config_aneg()`) is kept, though it normally writes nothing. |
| Extended page register accessors | a failed write returned as a positive value; the register-select writes unchecked | errors returned negative; the data access skipped after a failed select (0097) | Also upstream. |
| Switch setup errors | RAM initialisation timeout ignored; `-EPROBE_DEFER` from the interrupt lookups taken as no interrupt | setup fails or defers (0099) | |
| AFI injection header | DSTS set to the port number | DSTS set to the port's bit (0100) | No effect on the hardware. |
| VCAP netlink input | value length, VCAP type and rule id trusted | bounded and checked; rule copies freed; list changed under RTNL (0102) | The value overflowed the stack. |
| CBS parameters | used as given, burst in 32 bits | refused unless valid, as in lan966x; 64 bit burst, range checked (0103) | |
| PTP timestamping | FIFO stalled on a skipped entry; stamps a second early near a second boundary; `HWTSTAMP_FILTER_ALL` reported | FIFO advanced; stamps normalised; the trapped PTP event filter reported, ALL and NTP_ALL refused (0104) | ptp4l accepts the reported filters. |
| tc flower error paths | references dropped and rules left behind on failure | rolled back (0105) | |
| IS2 template destroy | whole `ANA_VCAP_S2_CFG` restored | only the template's lookup (0106) | |
| Cable test | LAN9645x tests pair A right after disabling autoneg; negative fault distances wrap | waits 100 ms first, on LAN9645x and LAN8814 (0070, 0072); distance clamped at 0 m (0071) | Pair A always read OK on the LAN9645x; distances of 42949672 m. |
| lan966x, sparx5 | the BSP's own drivers, converted to the new VCAP API | upstream drivers with only the VCAP API change (0069) | Not used on the PoE8; kept as close to stock as possible, but buildable. |

## 4. What was not ported

These were left out to keep the tree as close to stock Raspberry Pi as
possible:

* Bridge CFM switchdev extensions (`net/bridge/br_cfm*`, `br_netlink.c`,
  `br_private.h`, CFM UAPI in `if_bridge.h`/`if_link.h`/`rtnetlink.h`,
  `cfm_bridge.h`). Only used by lan966x/sparx5.
* lan966x, sparx5, lan969x switch drivers and their PCI/MFD glue, DPLL MFDs,
  Jaguar2/Ocelot PCI MFDs, FDMA PCI.
* Unrelated BSP PHY changes (marvell, mxl-gpy, mscc, microchip_t1s, sfp).
* `of: dynamic` changes, the `irq_chip_regs::polarity` revert,
  `irq-mscc-ocelot` changes, AT91/LAN966x SoC platform support.
* Microchip's own `arm64` `bcm2711_defconfig` changes. The stock RPi
  `bcm2711_defconfig` is unchanged; see section 5.

## 5. Kernel configuration

The stock `arch/arm64/configs/bcm2711_defconfig` is **unchanged**. The board
configuration is a fragment applied on top of it:

```sh
make ARCH=arm64 bcm2711_defconfig poe8_lan9645x.config
```

`arch/arm64/configs/poe8_lan9645x.config`, effect relative to stock:

| Option | Stock | PoE8 | Why |
|---|---|---|---|
| `LOCALVERSION` | `"-v8"` | `"-ipifonypoe-v8"` | Custom release tag |
| `IPV6` | m | **y** | Required for a built-in bridge (`BRIDGE depends on IPV6 \|\| IPV6=n`) |
| `BRIDGE` | m | **y** | The built-in MRP library calls into the bridge |
| `LLC`, `STP` | m | **y** | Selected by the built-in bridge |
| `NET_DSA` | m | **y** | Requested built in |
| `HSR` | n | **y** | HSR/PRP offload |
| `BRIDGE_MRP` | n | y | MRP offload |
| `NET_SWITCHDEV`, `DCB`, `PTP_1588_CLOCK` | | y | Offload infrastructure |
| `NET_SCH_CBS`, `NET_SCH_ETS`, `NET_SCH_TAPRIO`, `NET_ACT_VLAN`, `NET_ACT_GATE` | n | m | QoS/TSN offloads |
| `VCAP`, `AFI`, `MCHP_MRP` | n | y | Microchip switchcore libraries (bool) |
| `MCHP_QOS_NL`, `MCHP_MACT_DEBUGFS` | n | y | Shared QoS netlink family and MAC table debugfs (bool, BSP 2026.12). Selected by the switch driver, the second only with `DEBUG_FS`; not in the fragment |
| `NET_DSA_TAG_LAN9645X`, `NET_DSA_MICROCHIP_LAN9645X` | n | m | Switch |
| `MFD_MICROCHIP_LAN9645X_SPI`, `LAN9645X_OIC`, `PINCTRL_OCELOT`, `PINCTRL_MICROCHIP_SGPIO`, `PHY_LAN9645X_SERDES`, `MDIO_MSCC_MIIM`, `I2C_DESIGNWARE_PLATFORM`, `SFP` | n | m | Switch child devices |
| `MICREL_PHY` | y | y | (Already built in.) LAN9645x internal PHYs + LAN8814 |

Run `scripts/diffconfig` between a stock and a PoE8 `.config` to see the
full resolved difference. The only module-to-built-in changes are
`BRIDGE`, `IPV6`, `LLC`, `STP` and `NET_DSA`.

## 6. Device tree overlays and dtparams

All overlays build into `arch/arm64/boot/dts/overlays/*.dtbo` and are
documented in `arch/arm/boot/dts/overlays/README`.

### `mdh-cm4-net-lan9645x`

The overlay for the actual board, mdh-cm4-switch-poe-3 Rev 3.00. The
source is `arch/arm/boot/dts/overlays/mdh-cm4-net-lan9645x-overlay.dts`;
its header comment is the authoritative description of the port map,
pins and loading rules. In summary:

* `microchip,lan9645x-spi` (IC1, LAN96459F) on SPI0 CE0 at 10 MHz
* LAN9645x OIC output on LAN9645x `GPIO_33` (`irq0`) to CM4 GPIO 21,
  active low
* MIIM0 `mdio@4098`: LAN8814 (U18) at addresses 4–7, sharing an
  interrupt on CM4 GPIO 25. MIIM1 `mdio@40bc`: internal CuPHYs at
  addresses 1–5
* Switch ports: **0 = CPU port** (CuPHY 0 ↔ CM4 PHY, `ethernet = <&genet>`);
  1–4 CuPHY (`lan1`..`lan4`); 5–8 QSGMII via SerDes 0 to U18
  (`lan7`, `lan8`, `lan5`, `lan6`, named after the RJ jacks)
* CuPHY LED0 pins `GPIO_34/36/38/40`. All other `phy_led`-capable pins
  (`GPIO_35/37/39/41–43/46–50`) are set to GPIO inputs by the switch's
  `pinctrl-0`, so no LED signal is routed to a pin the board doesn't use.
  The pin map matches datasheet DS00006065 (alt 2: `GPIO_40/38/36/34` =
  `PHY1/2/3/4_LED0`). Ports 1–4 set their CuPHY's LEDs to push-pull drive
  (`microchip,led-drive-mode = <n 3>`) and single LED mode
  (`microchip,led-single-mode`): the LED is on for any link and blinks with
  activity. In the reset state (tri-color mode) the jack LEDs stayed dark.
* LAN8814 (RJ5–RJ8) LEDs: in the strap-selected KSZ9031 LED mode the wired
  LED was solid on link, with no activity blink. Each LAN8814 PHY node
  sets `microchip,led-enhanced-modes = <0 0>`: extended LED mode, both
  LED outputs in Enhanced Mode 0 (link/activity), so the wired LED is on
  for any link and blinks with traffic

**Base device tree:** `bcm2711-rpi-cm4-poe8.dtb` (patch 0030), selected in
`config.txt` with `device_tree=bcm2711-rpi-cm4-poe8.dtb`. It is the stock
`bcm2711-rpi-cm4` DT minus the SPI0 controller (`spi@7e204000`), its two
spidev children, the `spi0` alias and the `spi`/`spi_dma4` dtparams;
nothing else differs. GPIO 7–11 stay plain inputs (hi-z) until the overlay
is loaded. `dtparam=spi=on` and the `spi0-*cs` overlays do not work with
this DT, by design.

**Loading:** never from `config.txt`. The poe8 daemon (ipifony-poe8-go)
sequences the switch power rail, clock and reset, then runs
`dtoverlay mdh-cm4-net-lan9645x`. When the switch domain is powered down
it runs `dtoverlay -r mdh-cm4-net-lan9645x`. The overlay creates the whole
SPI0 controller node (as stock spi0 with `spi0-1cs cs0_pin=8`: GPIO 9–11
ALT0, CE0 on GPIO 8 via `cs-gpios`) with the switch inside it.
`spi0-1cs` is no longer used.

**SPI bus number:** with no `spi0` alias, the controller gets the first
dynamic bus number, one above the highest `spi` alias: `spi7` (the switch
is `spi7.0`). It is the same on every load, as long as no other
unaliased SPI controller holds bus 7. Look the device up by driver
(`microchip-lan9645x-spi`) or DT node, not by bus number.

**Important:** the LAN9645x MFD matches the MIIM nodes by `reg`
(`use_of_reg`: 0x4098, 0x40bc; SGPIO 0x40d4). The BSP EVB DTS and the
binding examples use `reg = <0>`, which would leave the MDIO buses unbound.

**No overlay memory-leak warnings:** the kernel warns ("OF: overlay:
WARNING: memory leak will occur if overlay removed") for each property
an overlay adds or changes on a node that was in the base tree. On
removal, such properties cannot be freed. The previous scheme
(`spi0-1cs` plus a spidev-disable fragment, on the stock DT) logged five
of these warnings. Every fragment of the current overlay only adds new
nodes: the SPI0 controller under `/soc`, its pin configurations under
`&gpio` (new node names, not the base `spi0_pins`/`spi0_cs_pins`), and
the LAN9645x clock under `/`. The `#address-cells`/`#size-cells` it
restates on `/soc` have the existing values, which the kernel accepts
without applying. So nothing is logged and nothing leaks.

### `cm4-emmc2-hs200` and `dtparam=sd_ddr_3v3`

```
dtoverlay=cm4-emmc2-hs200
dtparam=sd_ddr_3v3=off      # optional, see below
```

Configures `/emmc2bus/mmc@7e340000` as in upstream `bcm2711-rpi-cm4-io`:
`bus-width = <8>`, `vqmmc-supply = <&sd_io_1v8_reg>` (3.3/1.8V switchable,
expander GPIO 4), `vmmc-supply = <&sd_vcc_reg>` (expander GPIO 6),
`broken-cd`, `mmc-hs200-1_8v`, `status = "okay"`.

The stock RPi CM4 DT also sets `mmc-ddr-3_3v`, and an overlay cannot
delete a base-tree property. Patch 0023 adds the boolean base dtparam
`sd_ddr_3v3` (default on, so stock behaviour is unchanged).
`dtparam=sd_ddr_3v3=off` removes the property, and the node then matches
`bcm2711-rpi-cm4-io` exactly. Without it the MMC core still selects HS200
first; DDR at 3.3V would only be used as a fallback.

## 7. Modules and load order

Everything is autoloaded: udev loads modules by OF modalias, and the DSA
core requests the tag driver (`dsa_tag:id-30`) itself. No `modules-load.d`
entry is required. Deferred probing handles any ordering.

| Module | Loaded by |
|---|---|
| `spi_bcm2835` | udev (SPI0) |
| `lan9645x_spi` | udev (`microchip,lan9645x-spi`) |
| `irq_lan9645x_oic` | udev (`microchip,lan9645x-oic`) |
| `pinctrl_ocelot` | udev (`microchip,lan9645x-pinctrl`) |
| `mdio_mscc_miim` | udev (`microchip,lan966x-miim`) |
| `lan9645x_serdes` | udev (`microchip,lan9645x-serdes`), needs 0025 |
| `mchp_lan9645x` (+ deps `sch_mqprio_lib`, `sch_taprio`) | udev (`microchip,lan9645x-switch`) |
| `tag_lan9645x` | DSA core `request_module()` |

Built in: GENET, micrel, phylink, PTP, generic PHY, DSA, bridge, HSR,
VCAP/AFI/MRP, `mchp_qos_nl` and the MAC table debugfs library. The MFD uses its own regmap bus, so `regmap-spi` is not
needed. Only loaded if the matching DT nodes are added:
`i2c_designware_*`, `pinctrl_microchip_sgpio`, `sfp`. The tc
classifiers/actions/qdiscs load on demand.

Optional explicit order, matching the probe dependencies:

```
# /etc/modules-load.d/poe8-lan9645x.conf
spi_bcm2835
lan9645x_spi
irq_lan9645x_oic
pinctrl_ocelot
mdio_mscc_miim
lan9645x_serdes
tag_lan9645x
mchp_lan9645x
```

### Die temperatures (hwmon)

Two hwmon devices report die temperatures, each with `temp1_input` in
millidegrees Celsius. Find them by `name` under `/sys/class/hwmon/`; the
`hwmonN` numbers are not stable.

| `name` | Sensor | Registered by | Lifetime |
|---|---|---|---|
| `lan9645x` | Switch CHIP_TOP PVT sensor (DS00006065 §4.23.3.5) | `mchp_lan9645x` probe | Switch device (overlay loaded) |
| `lan8814` | LAN8814 package PVT sensor, extended page 4 (AN4284 §2.1.56–2.1.71) | the LAN8814 PHY that sets up the package | That PHY device (overlay loaded) |

Both convert the 10-bit sensor code with the LAN966x PVT polynomial from
`drivers/hwmon/lan966x-hwmon.c` (lib/polynomial). Microchip's 32-point
LAN8814 table follows the same curve to within 0.3 °C.

* **Switch:** the driver sets `PVT_SENSOR_CFG.SAMPLE_ENA` at probe and
  clears it on unbind. `PVT_CLK_CFG` (138, for the 165.625 MHz core clock),
  `TRIM_VAL` and `CONTINUOUS_MODE` keep their reset defaults. A read
  returns `-ENODATA` until `PVT_SENSOR_STAT.DATA_VALID` is set, about 16 ms
  after enabling. The hwmon device is registered before the DSA tree is
  set up, so it is there even if the tree never completes. Failing to
  register it only logs a warning.
* **LAN8814:** Microchip's MEPA sequence (`lan8814_pvt_init`): EP4.396 = 1
  (thermal comparator on; without it nothing is sampled), EP4.394 = 10 ms
  sample time, then clear EP4.384 bit 0 (`SEL_ENA`). The value is EP4.392
  bits 9:0, which read 0 (`-ENODATA`) until the first sample. A PHY reset
  returns EP4.384 to 0x0f01. `config_init` (run after every reset and on
  resume) restores the sensor if so, and a read that finds it lost
  restarts it and returns `-ENODATA`. EP4.406 (PSEL25) is never written:
  this board runs VDDAH at 3.3 V, and setting PSEL25 can damage the chip.
  Trim, thresholds and the interrupt mask (EP4.390 = 0x1f) are left alone.
* Both are devm-managed and go away when their device unbinds, e.g. on
  overlay removal. No DT or binding change is needed.
* Kconfig: `NET_DSA_MICROCHIP_LAN9645X` and `MICREL_PHY` now depend on
  `HWMON || HWMON=n` and select `POLYNOMIAL` if `HWMON` is set. With
  `HWMON=n`, both drivers build without the sensors.

## 8. Building

Cross-compiled out of tree (the source tree is left clean):

```sh
cd mdh-linux
make ARCH=arm64 CROSS_COMPILE=aarch64-linux-gnu- O=../build-mdh \
     bcm2711_defconfig poe8_lan9645x.config
make ARCH=arm64 CROSS_COMPILE=aarch64-linux-gnu- O=../build-mdh -j$(nproc) \
     Image modules dtbs
```

Toolchain used: `aarch64-linux-gnu-gcc` 15.2.0 (Ubuntu). Add `LOCALVERSION=`
on the command line to drop the trailing `+` that the build adds when
building from git.

To reproduce the series on a fresh `rpi-6.18.y` checkout at `33686318b4a9`:
`git am ../patches-6.18.68/*.patch` (tag `poe8-6.18.68-v1` is at 0108).
The 6.18.67 series applies on `5958a3136819` with
`git am ../patches-6.18.67/*.patch`. For the BSP 2026.09 version, apply
only 0001–0055 (tag `poe8-6.18.67-v2` is at 0053; 0054/0055 only move
this README). Tag `poe8-6.18.67-v3` is at 0074, before the shared QSGMII
link fixes, tag `poe8-6.18.67-v4` at 0077, before the OIC interrupt
fixes, tag `poe8-6.18.67-v5` at 0080, before the shutdown teardown, and
tag `poe8-6.18.67-v6` at 0082, before the MFD SPI fixes, tag
`poe8-6.18.67-v7` at 0087, before the MDIO controller fixes, and tag
`poe8-6.18.67-v8` at 0090, before the tag driver fixes, tag
`poe8-6.18.67-v9` at 0093, before the LAN8814 fixes, tag
`poe8-6.18.67-v10` at 0096, before the page register accessor fix,
tag `poe8-6.18.67-v11` at 0098, before the switch setup and AFI fixes,
tag `poe8-6.18.67-v12` at 0101, before the VCAP netlink, CBS, PTP and
tc flower fixes, and tag `poe8-6.18.67-v13` at 0107. For the original
6.18.65 series,
use `16ae2649dcfa` and `../patches-6.18.65/`.

## 9. Verification performed

* Full `Image modules dtbs` build with the PoE8 config: no errors, no
  warnings, no modpost errors. `uname -r` / vermagic is
  `6.18.65-ipifonypoe-v8+`.
* Module dependencies checked with `depmod` + `modprobe --show-depends`.
  OF modalias resolution checked for every compatible in the overlay.
  This found the missing SerDes `MODULE_DEVICE_TABLE` (fixed in 0025).
* Symbols confirmed present in `vmlinux` for the built-in bridge, HSR, DSA,
  VCAP, AFI and MRP code.
* `mdh-cm4-net-lan9645x.dtbo` (built by Kbuild, identical to a plain,
  warning-free `dtc` build) applied with `fdtoverlay` on top of
  `bcm2711-rpi-cm4-poe8.dtb`. The resulting SPI0 subtree was compared,
  with phandles resolved to node paths, against the previous stack
  (`bcm2711-rpi-cm4.dtb` + `spi0-1cs` + the previous overlay). It is
  identical apart from: an explicit `interrupt-parent` (the same GIC), the
  pin-config node names (same pins and functions), and the absence of the
  disabled spidev nodes.
* The overlay was checked against a simulation of the kernel's overlay
  warning rule (`drivers/of/overlay.c`). The simulation reproduces the
  five warnings of the previous scheme exactly, and finds none for the
  current overlay on `bcm2711-rpi-cm4-poe8.dtb`.
* `bcm2711-rpi-cm4-poe8.dtb` was compared with `bcm2711-rpi-cm4.dtb` at
  source level: the only differences are the removed SPI0 node, alias,
  labels and dtparams. `cm4-emmc2-hs200.dtbo` applied to
  `bcm2711-rpi-cm4.dtb`. The resulting emmc2
  node (with `mmc-ddr-3_3v` removed, as `dtparam=sd_ddr_3v3=off` does) was
  compared with `bcm2711-rpi-cm4-io.dtb` and matched exactly apart from
  phandle numbers.
* The exported patch files were checked to apply in order on the base
  and to reproduce the branch tree exactly.

**On hardware (mdh-cm4-switch-poe-3 Rev 3.00):** the kernel boots, the
daemon-loaded overlays probe the whole switch stack, and the ports link.
Reboot/shutdown oopses were found and fixed in 0027. With 0027 applied,
20 consecutive reboot/shutdown cycles completed with no hangs or errors.
The overlays can be loaded and removed at run time
(`mdh-cm4-net-lan9645x`, then `spi0-1cs`), which exercises the driver's
teardown path. That testing used the previous scheme. The current scheme
(0030/0031: the `bcm2711-rpi-cm4-poe8` base DT and a single overlay that
creates the SPI0 controller) was verified on the bench on 2026-12-02. It
loads and unloads at run time with no "OF: overlay: WARNING: memory leak
will occur if overlay removed" messages, and the switch probes on
`spi7.0`. The reboot/shutdown teardown test was also repeated with this
scheme, including the 0033 switch-driver change: at least 20 consecutive
cycles completed with no hangs or errors.
On 2026-12-02, the CuPHY LED pin mux was read back from the chip and
matched the overlay (`GPIO_34/36/38/40` in alt 2). `CUPHY_LED_CFG` read 0
(tri-color mode, open drain), and RJ1–RJ4 stayed dark. With patches
0033–0036 the LEDs of all eight jacks were then verified on the bench
(2026-12-02): each is on for any link and blinks with traffic. RJ1–RJ4
use CuPHY single LED mode with push-pull drive; RJ5–RJ8 use LAN8814
Enhanced Mode 0. The kernel used the poe8 base DT and the SPI0-creating
overlay (switch on `spi7.0`). The bench tools were
`tools/lan9645x-led-probe.py` (CHIP_TOP/GCB registers via
`/sys/kernel/debug/lan9645x/mem`) and `tools/lan8814-led-probe.py`
(LAN8814 extended pages via MII ioctls on lan5–lan8). Both live in the
build workspace, not in this tree. Note: that debugfs file has no
`llseek`. Access it with `pread`/`pwrite`. A `dd skip=` on it reads and
discards block by block at offset 0, which issues tens of thousands of
SPI transactions.

On 2026-12-03, the run-time unload fixes 0039–0043 were verified on the
bench: the overlay was removed and reloaded 43 times (40 daemon restarts
plus down/up/service tests). Each time, the number of PTP clocks went
back to 5 (1 with the switch down), with no stale ones. The allocated IRQ
numbers stayed flat (39 loaded, 31 down). All nine PHYs got their
interrupt after every reload (CuPHYs on IRQs 42–46), and none fell back
to polling. The `lan9645x`, `lan9645x/mem` and `lan9645x_sw` debugfs
entries went away on unload and were recreated on load. No `port@N`
"expected refcount 1 instead of 2" errors were logged. Unreclaimable
slab grew by about 15 kB per removal. Most of that was `proc_inode`,
`task_struct` and `vmap_area`, which looks like the test's own user-space
churn; no driver leak was traced. Three of the 43 removals hit the devlink
release race on `ethernet-switch@1`, which 0044 fixes.

On 2026-12-03, 0044 was verified on the bench (kernel
`6.18.65-ipifonypoe-v8-6`): 83 overlay removals and reloads plus 5 daemon
restarts in one boot. No removal hit the devlink release race (before
0044 it hit 3 of 43), and the kernel log had no OF errors, warnings or
call traces. The debugfs entries, PTP clocks, IRQ numbers and PHY
interrupts were correct after all 83 reloads. Unreclaimable slab rose
by about 1 MB and then stayed level. Comparing live objects per slab
cache across 30 removals, with 30 no-removal cycles before and after
as controls, found one leak: four kmalloc-64 objects per removal. An
allocation trace tied them to `__lan9645x_mdb_add()`. They are the CPU
port's host multicast entries, which DSA drops without calling
`.port_mdb_del`. 0046 fixes this. With 0046 the bench repeated the run
and found the leak gone, and no other problems. Every bug found by the
run-time unload testing is now fixed and verified on hardware. The
"Cleaning up multicast address" lines that DSA logs on every removal
are expected and do not mean a leak.

**Rebase onto 6.18.67 (2026-12-08), build and DT checks only:**
* Full `Image modules dtbs` build with the PoE8 config: no errors, no
  warnings, no modpost errors. Release `6.18.67-ipifonypoe-v8+`. Every
  option in `poe8_lan9645x.config` resolves as set. The other `.config`
  changes from 6.18.65 come from RPi's own `bcm2711_defconfig` updates
  (virtio, Yama, persistent keyrings, new sensor drivers), not from this
  series.
* `bcm2711-rpi-cm4-poe8.dtb` still differs from the new stock
  `bcm2711-rpi-cm4.dtb` only by the removed SPI0 node, alias, labels and
  dtparams. It is identical to the 6.18.65 build apart from phandle
  numbering.
* `mdh-cm4-net-lan9645x.dtbo` and `cm4-emmc2-hs200.dtbo` are identical to
  the 6.18.65 builds and apply to the new base DTB. The overlay-warning
  simulation again finds no property changed on a base-tree node.

**On hardware (2026-12-08): presumptive pass.** Key checks of the rebased
kernel were run on the mdh-cm4-switch-poe-3 Rev 3.00 board and passed.
The series was accepted on that basis and tagged `poe8-6.18.67-v1`. The
final results of the full hardware run (boot, switch probe and link,
overlay load/unload, reboot/shutdown cycling and jack LEDs) are still
pending. Record them here when they are in. The BSP 2026.12 run below
repeated boot, switch probe and link, overlay load/unload and reboot
cycling on the updated kernel; the jack LEDs were not rechecked.

**Die temperatures (0050/0051), verified on hardware (2026-12-09):** full
build with the PoE8 config, no errors or warnings. `W=1` is clean for the
new code, and both drivers also build with `HWMON=n`. On the
mdh-cm4-switch-poe-3 Rev 3.00 board, at room temperature, `lan9645x` read
81.7 °C and `lan8814` 55.2 °C. These match earlier direct register reads
(switch about 80 °C, code about 623; LAN8814 about 55 °C, code about 468)
within the sensors' ±1.5 °C sample noise. Also on the bench:
* `lan8814` read correctly before and after a link down/up on `lan5`.
* After a full power cycle of the switch domain, both hwmon devices came
  back and read correctly.
* Through the poe8 daemon's controlled restarts, all services restored
  correctly, the hwmon devices returned each time, and the kernel log
  showed nothing unexpected.

Not exercised: suspend/resume, and a LAN8814 reset with the overlay still
loaded. The code restores the PHY sensor in both cases.

**Update to BSP 2026.12 (0056–0074), build checks (2026-12-14/15):**
* Full `Image modules dtbs` build with the PoE8 config: no errors and no
  modpost errors. The one compiler warning, a `-Woverflow` in the BSP's
  new `lan9645x_ptp_hsr.c`, is fixed by 0073; the object's disassembly is
  identical before and after.
* Every option in `poe8_lan9645x.config` resolves as set; `MCHP_QOS_NL`
  and `MCHP_MACT_DEBUGFS` are selected automatically.
* The upstream lan966x, sparx5 and lan969x drivers build with
  `COMPILE_TEST` (0069). The cable-test fixes build cleanly with `W=1`.
* `bcm2711-rpi-cm4-poe8.dtb` and all `.dtbo` files are byte-identical to
  the 6.18.67 (BSP 2026.09) build. The update changes no DT source.
* The exported patch files apply in order on `5958a3136819` and reproduce
  the branch tree exactly.

**On hardware (2026-12-14), mdh-cm4-switch-poe-3 Rev 3.00, kernel
`6.18.67-ipifonypoe-v8-3` (0056–0069):** all passed.
* After every load the CPU conduit linked at 1 Gbps, so 0067 works. Without
  it the conduit's CuPHY would sit in coma mode.
* The new per-instance names: debugfs `lan9645x-spi7.0` and
  `lan9645x_sw-spi7.0` (with the new `mact` directory), IRQs
  `lan9645x-spi7.0-{oic,ptp,ptp-ext,ana}`, VCAP netlink platform `spi7.0`.
  The `mchp_qos_nl` family registers its platform as
  `microchip,lan9645x-spi@0`.
* Present: devlink shared buffers 0/1 and the regions `qsys_res_cfg` and
  `qsys_res_stat`; the generic netlink families `mchp_vcap_nl`,
  `mchp_afi` and `mchp_qos_nl`; 5 PTP clocks; both hwmon devices (switch
  72–75 °C, LAN8814 about 55 °C).
* The LAN8814 ports linked normally with the new `ANALOG_CONTROL_4`
  value: the uplink, then on RJ8, held 1 Gbps through all the tests, and
  a phone later moved to RJ7 linked at 1 Gbps.
* CPU-port link down/up, the test that once locked the switch, now with
  the BSP's MAC reset on link down: 10 renegotiations and 3 down/up cycles
  of `eth0`. The network was back each time within 3–7 s, with no flush
  timeouts or warnings.
* 20 overlay removals and reloads with the daemon stopped, then 3 daemon
  restarts. The network was back within 4–7 s each time. After every
  reload there were 5 PTP clocks, 39 allocated IRQ numbers, both debugfs
  directories and both hwmon devices. kmalloc-64 stayed level (about
  19,200 objects). Unreclaimable slab rose by about 9 kB per reload, which
  was not traced further. No warnings, OF errors, refcount errors or call
  traces were logged.
* 5 reboots (0068's shutdown path): each came back in 46–55 s with the
  switch, its links and the daemon up and a clean kernel log. The board's
  journal is not persistent and it has no pstore backend, so messages
  logged during shutdown itself could not be read.
* The switch PHC could be read, set, stepped and frequency-adjusted.

**Cable test (0070–0072), 2026-12-14/15.** The BSP's new LAN9645x cable
test reported pair A as OK on every run, on an empty port and on a cable
with an unpowered phone at the far end, where pairs B–D correctly read
open at 4.0 m and 5.6 m. The LinkMD register (0x12) was driven directly
through MII ioctls, with a delay between disabling autonegotiation and
starting pair A:

| Delay | LAN9645x pair A | LAN8814 pair A |
|---|---|---|
| ~0 ms (the driver's timing) | status normal, data 0xff: the test did not run | open, data 0x1c (4.8 m) or 0x0e/0x0f |
| 1–20 ms | fail, data 0x40 (the driver retries) | as at 0 ms |
| ≥ 50 ms | open, data 0x16 (0 m) | open, data 0x15/0x16 (0 m) |

With a powered phone attached, every pair reports fail with the
link-pulse flag (data 0x10) while the phone sends link pulses. That is
expected, and the driver retries it. Verified with kernel
`6.18.67-ipifonypoe-v8-5` (0056–0072):
* Empty LAN8814 ports: 18 of 18 runs open on all pairs at 0 m. Before
  0072 pair A read 4.8 m or 5.6 m in 10 of 22 runs.
* Empty CuPHY port: open on all pairs at 0 m in every checked run (13
  runs on the 0071 and 0072 kernels).
* Ports with powered phones: OK on all pairs in the runs that finished.
  On the LAN8814 port with a phone, the test had ended with no results on
  the 0070/0071 kernel, because the retries ran out on link pulses. With
  0072 it completed. Later runs showed that this varies from run to run
  (see the 2026-12-15 results below and section 10), so 0072 did not fix
  it.
* A test takes about 0.33 s, including the 100 ms wait.

A board observation, not a kernel one: on RJ1 a phone's 1 Gbps link
dropped after 1.2 s, repeatedly, until the phone fell back to 100 Mbps.
The same phone held 1 Gbps on RJ4 with the same kernel, so the cause is
in the RJ1 path or cable.

Not exercised on the 2026.12 update: poweroff, ptp4l synchronization,
the switch features (tc flower/VCAP rules, TAS, frame preemption, FRER;
HSR is disabled on this SKU), the jack LEDs, and suspend/resume. 0073
does not change the generated code; it is in the `v8-6` kernel tested
below.

**Shared QSGMII link fixes (0075/0076), 2026-12-15.** An external review
reported that bringing one LAN8814 port up or down reset the QSGMII link
of all four. Before the fix, on kernel `6.18.67-ipifonypoe-v8-5`, ftrace
and the switch's PCS registers showed:
* `ip link set lan5 down/up` called `serdes_set_mode()`, which resets
  SerDes 0. Afterwards the out-of-sync sticky bit (`DEV_PCS1G_STICKY`
  bit 0) was set on the `lan6` and `lan8` lanes. Their PCS link-down
  counters did not move, and no other port lost carrier: the ports take
  their link state from the PHY, not from in-band status. So the effect
  was a gap in traffic of a few milliseconds, not a link drop.
* `lan8814_config_init()`, and with it the unguarded QSGMII soft reset,
  did not run on `ip link` or on a successful cable test. It ran at PHY
  attach (each switch probe), on an MII BMCR reset, on resume, and when
  a cable test failed. The review was right about the code, but not
  about what triggers it.

The PCS registers were read through regmap debugfs:
`/sys/kernel/debug/regmap/spi7.0-dev<N>/registers`, offsets `68` (link
status), `6c` (link-down count) and `70` (sticky). `dev5`–`dev8` are
`lan7`, `lan8`, `lan5`, `lan6`. Nothing clears the sticky bits while
the switch runs. They read 0 again after a reboot, and also after the
overlay reloads of the OIC tests below.

Verified on hardware with kernel `6.18.67-ipifonypoe-v8-6` (0056–0076),
with the phone on `lan7` at 10.10.60.17 as a live load:
* 6 down/up cycles of the empty `lan5`, `lan6` and `lan8`, with
  2 ms-interval pings to the phone throughout: 0 of 15,000 lost, and the
  sticky bits and link-down counters of the other lanes stayed at 0.
  `serdes_set_mode()` returned in about 6.5 µs; the full setup takes
  about 18 ms.
* With `lan5`, `lan6` and `lan8` administratively down, a down/up of
  `lan7` ran the full setup (18.3 ms), and the phone came back. When the
  three came back up, each skipped the setup, with no lost pings.
* 20 overlay removals and reloads: each load probed the four LAN8814s
  and ran `config_init` four times, and `phy_package_probe_once()` and
  `phy_package_init_once()` each returned true once. So the QSGMII soft
  reset ran once per package. After every reload all four lanes had link
  and sync, the uplink was back in 4–9 s and the phone in 1–8 s. PTP
  clocks, IRQs, debugfs and hwmon stayed level, and no suspicious
  kernel messages were logged.
* 5 reboots: back in 38–45 s. After each one all four lanes had link and
  sync, the other lanes' sticky bits were clear, and the phone answered
  20 of 20 pings. The kernel log was clean.
* Cable tests, with pings to the phone running: the empty `lan5`, `lan6`
  and `lan8` read open at 0 m on all pairs in 9 of 9 runs, with no lost
  pings, and the empty CuPHY `lan2` likewise in 2 of 2. The CuPHY phones
  on `lan3` and `lan4` gave 4 OK pairs in 5 of 6 runs, and 3 in the
  other. The LAN8814 phone on `lan7` returned results (4 OK pairs) in only
  1 of 8 runs. In a traced run that returned nothing, every pair read
  "fail, link pulses" through all 20 retries. Neither fix touches the cable test
  path; see section 10.

**OIC interrupt fixes (0078/0079), 2026-12-15.** A second external
review reported several faults in `irq-lan9645x-oic`. Checked against
the code, the LAN9645xF register reference and the running board:
* Real: the IRQ thread re-enabled sources disabled while it ran, and the
  bus sync left the destination map stale once a bank had no enabled
  source. Together they can storm the host line. On the PoE8 that needs
  a child IRQ freed while the thread services it, with nothing else
  enabled in its bank (switch teardown), or the core's spurious-interrupt
  detector disabling a child. The second case turns one misbehaving
  source into the loss of every switch interrupt, including the CuPHY
  link interrupts of `lan1`–`lan4`.
* Harmless here: the bus sync cleared the sticky bits of enabled sources
  and could re-enable a source in service. All sources are level
  triggered (`INTR_TRIGGER` is left at its reset value), and a level
  source's sticky bit cannot be cleared while the source is asserted.
* Not reachable here: 0042's unbalanced `disable_irq()` on unbind.
  GPIO 21 has no other user, and the next request resets its depth.
* Correct by coincidence here: the drive-mode write, because the PoE8
  uses output 0.

The OIC registers were read through
`/sys/kernel/debug/regmap/spi7.0-cpu_intr/registers`: `30` `INTR_ENA`,
`58` `DST_INTR_MAP` of output 0 (`EXT0`), `b8` `EXT_DST_INTR_DRV`.

Verified on hardware with kernel `6.18.67-ipifonypoe-v8-7` (0056–0079):
* 20 overlay removals and reloads, each removal 0–4 s after an
  autoneg restart on the phones on `lan3` and `lan4`, so that CuPHY
  interrupts arrive around teardown. After every load `INTR_ENA` and the
  map were both `0x0c03f000` (CuPHYs, ANA, PTP), the drive register 1,
  the host IRQ's disable depth 0, and all 8 child IRQs present. Each
  removal freed the host IRQ. An autoneg restart on `lan3` after each
  load raised the CuPHY 3 and host counts. Uplink back in 4–9 s, phone
  on `lan7` in 1–8 s; IRQ count steady at 40; no suspicious kernel
  messages.
* Switch driver unbound alone, OIC still bound, so all its child IRQs
  were freed: `INTR_ENA` and the map both read 0. Before 0078 the map
  would have kept the last freed source. (The rebind that followed is
  covered in section 10.)
* 6 down/up cycles of `lan5`, `lan6` and `lan8` with 2 ms pings to the
  phone on `lan7`: 0 of 15,000 lost; QSGMII sticky bits and link-down
  counters stayed 0.

**Shutdown teardown (0081), 2026-12-15.** A third external review
reported use-after-free at reboot. Its premise was right, and 0068
already said so: `spi-bcm2835` unbinds the switch right after its
`.shutdown`. Of its details:
* The CPU port's phylink does stay running, but not through a 1 Hz PCS
  poll timer, as claimed: phylink polls the PCS only for in-band
  autonegotiation, and port 0 uses `phy-handle`. The real path: closing
  eth0 powers down the CM4's PHY, CuPHY 0 loses link and interrupts, and
  if that is handled after the switch is freed, phylink calls
  `mac_link_down()` through the freed `dsa_switch` (or, after the MIIM bus
  has unbound, `phy_interrupt()` dereferences a NULL driver). The windows
  are short.
* The MRP works it named (`ring_loc_work`, `in_loc_work`) do not exist in
  this tree; the lan9645x MRP code has no works or timers.
* The netlink families, debugfs entries, user netdevs and devlink
  instance do keep pointing at freed memory, but only user space reaches
  them, and it has exited before `device_shutdown()`.

Messages logged during shutdown were read from pstore: the board's
`config.txt` now has `dtoverlay=ramoops-pi4,total-size=0x20000,console-size=0x8000`,
and `systemd-pstore` saves the previous boot's console to
`/var/lib/systemd/pstore/`. The console log level was raised before each
test reboot (5 for the first round; 7, with `initcall_debug` and systemd
logging to the kernel log, for the others).

Before the fix, on kernel `6.18.67-ipifonypoe-v8-7`, 59 reboots: every
completed shutdown logged five warnings, `remove_proc_entry: removing
non-empty directory 'irq/47', leaking at least
'lan9645x-miim1.5.auto-mii:01'` and likewise for IRQs 43–46, as the OIC
disposed of mappings whose PHY interrupts were never freed. Once,
printing the first of them stalled a CPU for 54 s (an RCU stall); that
shutdown still completed. No oops or use-after-free was recorded.
Shutdown took 6.0–8.1 s from the reboot request to "Restarting system"
at log level 5, 7.4–11.1 s at level 7.

Verified on hardware with kernel `6.18.67-ipifonypoe-v8-8` (0056–0081):
* 20 reboots at log level 7: every completed shutdown ran the full
  switch teardown (ports unregistered, DSA tree torn down) in about
  0.6 s, with no warnings, oops or stalls. Shutdown took 6.3–8.8 s.
* 20 overlay removals and reloads (`reload4.sh`, as for 0078): all
  passed, with interrupt delivery on every cycle and no kernel
  messages.
* 25 further reboots, each at 60 s uptime or later (20 cycles) or after
  waiting up to 4 minutes for cloud-init's final stage (5 cycles): all
  completed, with no warnings. Shutdown took 5.0–9.3 s.
* Not tested: poweroff, which leaves the board off. Its kernel path is
  the same as a reboot's up to the last step.
* Not a kernel shutdown problem, and unchanged by 0081: 9 of the 104
  reboots on the two kernels hung, and the hardware watchdog reset the
  board about 46 s after the request, before `device_shutdown()` began.
  In the 5 hangs with systemd's log captured, cloud-init's final stage
  (`cloud-final.service`) was still running; systemd stopped it, then
  logged nothing more, while the kernel kept logging link changes. The
  hung-task detector (10 s) reported nothing. In no reboot without
  cloud-final running did this happen. With cloud-init then disabled
  (`cloud-init=disabled` on the kernel command line), 20 reboots at the
  same point after boot had no hang, no warnings and no oops; the
  shutdown itself took 3.6–4.3 s (about 8 s in 5 of them), as before.
  See section 10.

**MFD SPI fixes (0083–0086), 2026-12-15.** A fourth external review
reported five bugs in `lan9645x-spi.c`. All five hold, checked against
the driver, the MFD core, `spi-bcm2835` and the LAN9645xF register
reference; none matters at the PoE8's settings:
* The read buffer: it overruns only above 59.25 MHz (the PoE8 runs
  10 MHz, 3 padding bytes), and `spi-bcm2835` uses DMA only from 96
  bytes. The review's note that the per-target regmaps are not
  serialised is no bug as the code stands: each read has its own
  buffer and `spi_sync()` serialises the bus. It would matter only for
  a shared buffer, which `spi_write_then_read()` locks itself.
* The reset poll: the register reference confirms that `SOFT_SWC_RST`
  resets the serial interface to big-endian and 15 padding bytes. An
  early end of the poll would fail the setup that follows, which never
  happened in over 100 probes. The review's comparison with
  `lan9645x_main.c` is wrong: that file does not poll this register.
* `IF_STAT` is a sticky bit (type "he" in the register reference),
  set only by a read with too few padding bytes.
* SGPIO: the binding example's SGPIO and MIIM nodes have `reg = <0>`,
  which matches no `of_reg`; the PoE8 overlay gives the MIIM nodes
  their real addresses and has no SGPIO node.
* debugfs: on this board `/sys/kernel/debug` is 0750 root:sudo, so the
  0666 `mem` file was writable by the sudo group without sudo.

Verified on hardware with kernel `6.18.67-ipifonypoe-v8-9` (0056–0086):
* Every probe set up the interface with 3 padding bytes at 10 MHz, with
  no `IF_STAT` warning: 42 setups over 21 probes (boot and 20 overlay
  reloads). `IF_CFGSTAT` then read 0x3 and `IF_CTRL` 0x0.
* debugfs `mem` (now 0600): `CHIP_ID`, `IF_CTRL` and `IF_CFGSTAT` read
  the same as through the regmap debugfs; two values written to `GPR`
  read back exactly; a 2-byte read gets -EINVAL; user `nobody` is
  refused.
* 20 overlay removals and reloads (`reload4.sh`): all passed, with the
  OIC registers correct and interrupt delivery on every cycle, and
  steady IRQ, debugfs and hwmon counts.
* 10 reboots: no hangs, warnings or oops; full switch teardown in each,
  and the shutdown itself took 3.5–4.1 s (once 7.4 s), as with v8-8.
* 5,000 flood pings of 1,000 bytes to the phones on `lan4` and `lan7`:
  none lost. The phone on `lan3` answered only two in three at flood
  rate, while the switch counters showed every request sent to it and
  no drops; at a normal rate it answered all.
* Not exercised: a latched `IF_STAT`, a slow reset, and clocks above
  59.25 MHz, none of which can be set up safely on the board.

**MDIO controller fixes (0088/0089), 2026-12-16.** A fifth external
review reported three bugs in `mdio-mscc-miim.c`. All three hold,
checked against the driver and the LAN9645xF register reference, whose
`MII_STATUS.MIIM_STAT_OPR_PEND` description reads "The MIIM controller
has a CMD fifo of depth one. When this field is 0, then it is safe to
write another MIIM command":
* The clause 45 address and data commands were queued back to back.
  At the PoE8's MDC prescaler (50, the reset value) and SPI speed the
  window is narrow but real.
* The start-of-frame field could change while a frame was on the wire.
  It changed value only on a switch between clause 22 and 45. The
  missing `mii_status_offset` is harmless on the LAN9645x (offset 0)
  but on Seville (VSC9953) made every clause 22 access modify another
  GCB register; that regression came with the BSP's clause 45 patch.
* A failed status read passed for ready, depending on the error code.
  This, and the missing `else` in the poll macro, are upstream bugs.

None can occur on the PoE8 in normal use. All its PHYs are clause 22
devices: MMD registers are reached through registers 13 and 14, and the
DT-registered buses skip the clause 45 scan. An ftrace of the four
MIIM entry points on 2026-12-15 (kernel v8-9) counted 310 clause 22
reads, 190 writes and no clause 45 accesses over EEE and link queries
on all ports, hwmon reads, autoneg restarts and port bounces, and 640
reads, 1,998 writes and none over an overlay reload. The poe8 daemon
does no MDIO access of its own (I2C, mailbox and GPIO ioctls only); it
reads the LAN8814 temperature through hwmon. Clause 45 frames could be
sent only by root, with `SIOCGMIIREG` and a clause 45 PHY ID.

Neither the LAN8814 nor the CuPHYs answer clause 45 frames: every
clause 45 read returns -EIO (the controller's error status), on v8-9 as
on v8-10. The LAN8814 datasheet warns that it "may respond to Clause 45
accesses and so must not be mixed with Clause 45 devices on the same
MDIO bus"; it did not respond here. So the data phase could not be
verified on this board. Verified with kernel `6.18.67-ipifonypoe-v8-10`
(0001–0090), with the same tests run first on v8-9 for comparison:
* PHY IDs through `SIOCGMIIREG` read correctly (0x0022/0x1664 LAN8814,
  0x0022/0x16d0 CuPHY). 400 clause 45 reads, each between two clause 22
  ID reads, on `lan5` (LAN8814) and on `lan2` (CuPHY): no clause 22 read
  wrong, so the switch back from clause 45 works. All links and PHY
  settings stayed unchanged.
* A clause 22 read through `SIOCGMIIREG` took 127.7 µs, against
  139.6 µs on v8-9, as `MII_CFG` is no longer read on each access.
* 20 overlay removals and reloads (`reload4.sh`): all passed, with no
  kernel messages.
* 5 reboots: no warnings or oops; the shutdown took 3.6–3.8 s (once
  8.1 s).
* 5,000 flood pings of 1,000 bytes to the phones on `lan4` and `lan7`:
  none lost.

**Tag driver fixes (0091/0092), 2026-12-16.** A sixth external review
made four claims about `tag_lan9645x`. Checked against the DSA core,
bcmgenet, the HSR driver and the LAN9645xF datasheet:
* A double free when an offloaded VLAN tag cannot be pushed: true
  (0091). Unreachable on the PoE8: the user ports show
  `tx-vlan-offload: off [fixed]`, inherited from bcmgenet, so the core
  puts the tag in the frame before DSA sees it.
* `vlan_remove_tag()` corrupting cloned skbs: false. `dsa_user_xmit()`
  un-clones the header with `skb_ensure_writable_head_tail()` before
  calling the tagger, which the upstream Ocelot tagger relies on too.
  The path is in use here (`br0` has VLAN filtering on). The review
  missed the real gap there, a too-short 0x8100 frame (0091).
* Unchecked header pulls on receive: true as code (0092), unreachable
  on the PoE8: every frame on the conduit comes from the switch's CPU
  port with prefix and IFH, and bcmgenet delivers each frame in one
  linear buffer. The RCT trim cannot underflow either: the switch sets
  `RCT_AVAIL` only for a valid trailer on a port with
  `ANA:PORT:RED_CFG.PRP_AWARE_ENA`.
* Minimum-size PRP frames dropped by `lan9645x_has_rct()`: false. It
  runs only on transmit, with the IFH in front, and its 66-byte minimum
  matches the HSR driver, which pads a PRP frame to 60 bytes before
  appending the 6-byte RCT. Not changed. The PoE8 does not use PRP.

None of the changes alters a frame that is handled correctly today.

Bench on board 1 (`6.18.67-ipifonypoe-v8-11`, 0091–0093 on top of v8),
all PASS:
* 20 overlay reloads (`reload4`): 20/20, OIC state and interrupt
  delivery correct in every cycle.
* 1000 14-byte frames with EtherType 0x8100, sent from a raw socket
  on lan4: all 1000 dropped in `dsa_user_xmit()` (`skb:kfree_skb`), none
  counted by the switch.
* 1000 200-byte frames tagged VID 100 on lan4, with `tcpdump` on the
  port so the skbs reach DSA cloned: all 1000 sent by the switch
  (`tx_uc`), the conduit sending 224 bytes each (tag removed, IFH
  added). `tcpdump` captured them with the tag intact.
* 10,000-packet flood pings to the lan4 and lan7 phones with `tcpdump`
  on the port: 0 loss, 20,000 packets captured per port, none dropped.
* No new kernel warnings.

**LAN8814 interrupt fix (0094), 2026-12-16.** A seventh external
review made two claims about the LAN8814 (and LAN8842) interrupt
handler:
* A failed read never ends the `PTP_TSU_INT_STS` loop: true, and the
  timestamp FIFO loops it calls had the same flaw. An error passed as
  status (0xfffb for `-EIO`) also flushes both timestamp FIFOs, and the
  receive loop allocates an entry per pass, so memory grows without
  limit. phylib holds `phydev->lock` around the handler, and the four
  LAN8814 PHYs share the level-triggered GPIO25 line, so one stuck
  handler would stop link interrupts on lan5–lan8, freeze that port's
  PHY state machine and hang the next overlay removal. It needs an MDIO
  read error inside the handler, which has not been seen on the PoE8.
* GPIO capture (PTP external timestamp) events can never be delivered
  because their check follows the loop: false here. The quoted check
  is not in this tree. `lan8814_handle_gpio_interrupt()` runs
  unconditionally after the loop and reads `PTP_GPIO_CAP_STS` itself;
  `PTP_TSU_INT_STS` has no GPIO bit (AN4284: bits 15:4 reserved). It did
  take a failed read of `PTP_GPIO_CAP_STS` as a capture (0094).

PTP is not in use on the PoE8. 0094 changes nothing when the reads
succeed.

**LAN8814 works (0095), 2026-12-16.** An eighth external review said
the BSP's `lan8814_phy_aneg_work()` and `lan8814_phy_force_work()` run
unlocked and race phylib, ethtool and the cable test:
* No `phydev->lock`, and `genphy_config_aneg()` called without it:
  true; the call also rewrites `phydev->advertising`.
* Autoneg re-enabled during a cable test: true. The test clears
  `BMCR_ANENABLE`, and that makes `genphy_config_aneg()` restart
  autoneg. Starting a test does not reset the work's counter, so this is
  reachable on a lan5–lan8 port with a live partner.
* Reading `MII_BMSR` consumes latched link drops: not in the autoneg
  work, which reads it only when phylib already has the link down (and
  `genphy_update_link()` then reads it twice anyway); possible in the
  forced-speed work, which only runs on a forced port.
* Unchecked reads: in the autoneg work, harmless (an error read as
  autoneg complete); the forced-speed work checked them, but stopped
  for good on an error.
* `check_link` racing `lan8814_read_status()`: that function is not
  used (the LAN8814 uses `ksz9031_read_status()`); the real races were
  with `lan8814_config_aneg()` and `lan8814_link_change_notify()`.
* Its advice to use `mutex_trylock()` is right: `lan8814_config_aneg()`
  and `lan8814_suspend()` hold the lock while they wait for the work.

Also found: with autoneg enabled and the advertisement unchanged,
`genphy_config_aneg()` writes nothing, so the work's "kick" restarts
autoneg only in cases like the cable test above. It is kept as in the
BSP. The works act only in `PHY_NOLINK` now, so they do nothing while a
port has link, is down or is under test.

Bench on board 1 (`6.18.67-ipifonypoe-v8-12`, 0094–0096 on top of v9),
all PASS:
* ftrace of the autoneg work: 40 runs in 10 s (once a second on each of
  lan5–lan8) and 60 MDIO reads, two per run on the three ports without
  link and none on lan7, which has link. No writes.
* lan5 down: its work stops (20 reads per 5 s instead of 30); it
  resumes when the port comes back up.
* lan6 forced to 100 Mb/s: the autoneg work stops and the forced-speed
  work runs once a second with one read; with autoneg back on, the
  reverse.
* Three autoneg restarts on lan7: link back after about 4 s each time,
  the phone answering pings, two LAN8814 interrupts per restart.
* 20 overlay reloads (`reload4`): 20/20, the lan7 phone answering
  within 9 s of each reload, OIC state and interrupt delivery correct in
  every cycle. The autoneg works were running again afterwards.
* No new kernel warnings.

The error paths were checked by review only.

**Page register accessors (0097), 2026-12-17.** A ninth external
review made three claims about the LAN8814 driver, and a tenth three
about its PTP code and the LAN9645x internal PHY. Checked against the code,
upstream (`rpi-7.4.y`), the Microchip BSPs since 2023, the LAN8814D data
sheet and AN4284, and on the board:
* `lanphy_write_page_reg()` returns a failed write as a positive value:
  true, and the three register-select writes of all the accessors were
  unchecked. Fixed (0097).
* `priv->rev` is never read on the LAN8814, so its revision A–C
  workarounds run on the PoE8's D0 parts (PHY ID 0x00221664): true, but
  no Microchip BSP has ever set it, so they have always run everywhere,
  including in all testing here. The A/B swap duplicates upstream's
  unconditional write; what the strap override does on D0 is not
  documented. Not changed.
* The LAN8842 PTP helpers use the LAN8814's private data layout: true,
  and upstream; the PoE8 has no LAN8842, and its internal PHYs use the
  LAN8814 layout. Not changed.
* PTP latencies: a link change restores the uncorrected latencies, and
  moving from one-step to two-step leaves one-step insertion on (true);
  corrected values carried across a reload (false: probe resets the
  timestamp unit first). PTP is not used on the PoE8. Not changed.
* A falling-edge capture reads one rising-edge register, a PLL error
  leaks the PHC, and the package join is unchecked: true, but PTP is not
  used, and the PLL path needs `microchip,1588-clock-freq`, which the
  overlay does not set. Not changed.
* The LAN9645x internal PHY's interrupt setup writes registers 25 and 31
  whole and only when enabling: true, as upstream; harmless with the
  OIC's edge-triggered sources. Its `genphy_resume()` loses the
  interrupt setup after power-down: false. Taking lan3 down and up left
  the registers as they were, and its link-up interrupt arrived. Not
  changed.

Bench on board 1 (`6.18.67-ipifonypoe-v8-13`, 0097 on top of v10), all
PASS:
* All nine PHYs bound; links as before.
* 50 SQI reads on lan7: 48 at 7/7 and 2 at 6/7, none failed.
* The LAN8814 and LAN9645x temperature sensors read before and after
  the reloads, so their setup worked on every probe.
* 20 overlay reloads (`reload4`): 20/20, the lan7 phone answering
  within 7 s of each reload, OIC state and interrupt delivery correct in
  every cycle.
* No new kernel warnings and no page register error messages.

The error paths were checked by review only.

**Switch setup and AFI fixes (0099/0100), 2026-12-17.** An eleventh
external review made two claims about the LAN9645x switch driver,
checked against the code, the data sheet, the register reference, the
BSP's lan966x driver and on the board:
* The frames sent for the AFI to capture carry the port number in DSTS,
  a port set, so they would be dropped (port 0), sent out the wrong
  port, or copied to several: the code is as described, the effects are
  not. With fast injection of 1000 frames on lan7, lan4, lan3 and lan6
  (chip ports 5, 4, 3, 8) every frame left through the requested port
  (1008, as the AFI rounds up to whole sequences), none through the
  ports DSTS decoded to (lan1 stayed within its own background), and
  none reached the CPU; the AFI frame table recorded destination 0 for
  each. The AFI takes a frame marked for it whatever its DSTS and
  injects through the port of its own DTI or TTI entry. Port 0 is the
  CPU port, which neither the AFI interface nor MRP can use. Fixed for
  consistency (0100).
* Setup errors: the port number check accepted one past the end of
  `ports[]` (true, but the DSA core rejects such a port first); a node
  reference leaked on one error path, the switch reset's result and the
  delay parser's result were ignored, and `-EPROBE_DEFER` from the
  interrupt lookups was taken as "no interrupt" (true). On the PoE8
  fw_devlink holds the switch back until the OIC has bound, and its
  ports have no child nodes. All fixed except the delay parser (0099),
  for the reason in the table above.

Bench on board 1 (`6.18.67-ipifonypoe-v8-14`, 0099/0100 on top of v11),
all PASS:
* The switch probed with its ptp, ptp-ext and ana interrupts, at boot
  and after every reload.
* The AFI test above repeated: the same result, and still destination 0
  in the frame table, so the AFI does not derive it from DSTS.
* 20 overlay reloads (`reload4`): 20/20, the lan7 phone answering
  within 7 s of each reload, OIC state and interrupt delivery correct in
  every cycle.
* No new kernel warnings.

The deferral and RAM timeout paths were checked by review only.

**VCAP netlink, CBS, PTP and tc flower fixes (0102–0106), 2026-12-17.**
A twelfth external review made claims about PTP, TSN/QoS, tc
flower/VCAP, bridging, MRP/HSR, the VCAP, MRP, AFI and QoS netlink
libraries and the core hooks. They were checked against the code, the
upstream lan966x/sparx5 drivers and the board. About a quarter were
false, often with the wrong function or mechanism, and almost all are in
BSP code. Only the VCAP netlink stack overflow was reachable on the
PoE8 as configured. The VCAP netlink, CBS, PTP and tc flower/VCAP flaws
that were real were fixed (0102–0106). The rest were not adopted: either
not real, not reachable, or left to the BSP.

Bench on board 1 (`6.18.67-ipifonypoe-v8-15`, 0102–0106 on top of v12),
all PASS:
* VCAP netlink (a client for the `mchp_vcap_nl` family): VCAP types the
  switch does not have (1, 2, 5) refused as invalid, and types past the
  range (6, 200, 255) by the policy; values of 33 and 4000 bytes
  refused without harm; an unknown rule id refused by every command.
  1000 rounds of get and counter reset on each of the 8 ES0 rules
  (16,000 commands) left the kmalloc caches unchanged.
* CBS on lan2: a send slope of 0, all zero parameters, and
  locredit > hicredit refused with the registers untouched; class A
  parameters (20 Mbit/s) programmed as `QSYS_CIR_CFG` rate 200, burst 1;
  a credit range of ±2,000,000 bytes, which wrapped before, refused as
  past the burst field, keeping the previous shaper; delete turns the
  shaper off.
* PTP on lan4 (the switch PHC): 220 of 220 TX timestamps within the
  window of PHC reads around the send, every fourth sent in the last
  2 ms of a second; the ptp interrupt count rose by the frame count.
  With `ptp/enable_log` on, short non-PTP frames timestamped on request
  were stamped with no fault. RX filter requests map to `PTP_V1_L4_EVENT`
  and `PTP_V2_EVENT`; ALL and NTP_ALL are refused with `ERANGE`; the
  PTP trap rules appear in and leave the VCAP with the setting.
* tc flower on lan2/lan6: with a matchall mirror from lan2 to lan5, a
  flower mirror on lan6 to lan8 refused three times, the lan5 mirror
  staying in `ANA_MIRRORPORTS`; a flower mirror to lan5 shares it and
  keeps it after the matchall is deleted; once both are gone a mirror to
  lan8 is accepted. 900 ES0 filter adds and deletes showed no leak in
  the driver.
* IS2 chain templates (`protocol ip`) on both lookups of lan2:
  destroying lookup 0's template left lookup 1's frame type selectors in
  `ANA_VCAP_S2_CFG`, and destroying both restored the original value.
* 20 overlay reloads (`reload4`): 20/20, OIC state and interrupt
  delivery correct in every cycle; the VCAP netlink family registered
  and unregistered cleanly each time, and answered as before
  afterwards.
* No new kernel warnings.

The RX timestamp path, the PTP FIFO skip, the 16 ns normalisation and
the multi-rule flower rollback were checked by review only (the board's
PTP is not in use, and no flower filter here needs several rules).

**Rebase onto 6.18.68 (2026-12-17):** every source
directory the series changes (26, from the LAN9645x, VCAP, MRP, AFI and
MAC table drivers to `net/core`, `net/dsa`, `net/packet`, `net/hsr`,
GENET, micrel, MDIO, MFD, irqchip and i2c-designware) built with the
PoE8 config on the new base with no errors and no warnings. The
upstream commit closest to the series is "net: phy: don't require RTNL
to detach a PHY from an unregistered netdev", which the overlay reloads
exercise.

Bench on board 1 (`6.18.68-ipifonypoe-v8-1`, 0001–0108), all PASS:
* Boot: the switch probed with its OIC, ptp, ptp-ext and ana
  interrupts, the three switch PHCs and the VCAP netlink family; lan1,
  lan3, lan4 and lan7 up, the bridge's VLAN 1 on every port, the phones
  reachable. No kernel warnings; the only noise is the MFD core's
  "Failed to locate of_node" for the cells the PoE8 DT does not
  describe, as before.
* CuPHY interrupts reach the host (an autoneg restart on lan3: two
  interrupts, link back in 4 s).
* VCAP netlink: the same answers to bad VCAP types, rule ids and values
  as on 6.18.67; 1,600 get and counter reset commands.
* PTP on lan4: 120 of 120 TX timestamps within the window, including
  short non-PTP frames with `ptp/enable_log` on; one ptp interrupt per
  frame; the RX filter mapping and the trap rules as on 6.18.67.
* 20 overlay reloads (`reload4`): 20/20, the uplink back within 6 s and
  the phones within 7 s of each, OIC state and interrupt delivery
  correct in every cycle, the VCAP netlink family registered and
  unregistered cleanly each time.

**Not yet done:** full runtime testing of the switch features, and
building each commit on its own (bisectability). Within the 2026.12
update, 0059–0065 are known not to build the LAN9645x switch driver:
0059 renames the DSA redundancy hook and 0061 changes the VCAP callbacks,
and the driver is converted only in 0066. `dt_binding_check` was
run on 2026-12-04. The errors it reports are in Microchip's LAN9645x
binding YAMLs. They are accepted, and the bindings are deliberately left
as the BSP has them, because the upstream bindings are still changing.

## 10. Known issues, caveats and TODO

* **Socket option 85 is shared:** since 6.18.66, stable assigns 85 to
  `SO_RIGHTS_NOTRUNC`, an AF_UNIX `setsockopt()` option. Microchip's
  `SO_REDUNDANCY`/`SCM_REDUNDANCY` also uses 85. Both are defined. They
  never meet in the kernel, because `SCM_REDUNDANCY` is only used as a
  `SOL_SOCKET` control-message type (on transmit in `__sock_cmsg_send()`,
  and on AF_PACKET receive). 85 is kept for binary compatibility with
  Microchip user space. BSP 2026.12 (on 6.18.51) still uses 85; revisit
  if a later Microchip BSP renumbers it.
  HSR is disabled in hardware on the PoE8's LAN96459 SKU (`hsr_dis=1`), so
  nothing on this board uses it today.
* **UAPI not allocated upstream:** `SO_REDUNDANCY`/`SCM_REDUNDANCY` = 85,
  `IFLA_BRIDGE_MRP_START_TEST_BEST_MAC`, and `best_mac` in
  `struct br_mrp_start_test`. User space that uses these (Microchip's
  ptp4l/MRP tools) is tied to this kernel. `DSA_TAG_PROTO_LAN9645X` = 30
  is likewise not allocated upstream.
* **Errors in the BSP binding docs:** the `microchip,lan9645x-switch` and
  `microchip,lan9645x` examples use the removed `LAN9645X_CU()` macro and
  `reg = <0>` for MIIM nodes (see section 6). Since BSP 2026.12 the switch
  binding also still documents `microchip,shadow-ports`, which the driver
  no longer reads. The PoE8 overlay never used it.
* **Names changed in BSP 2026.12:** resources are now named after the SPI
  device, `spi7.0` on the PoE8. The MFD debugfs directory `lan9645x` is
  now `lan9645x-spi7.0` (register file `lan9645x-spi7.0/mem`), and the
  switch's `lan9645x_sw` is `lan9645x_sw-spi7.0`. IRQs are
  `lan9645x-spi7.0-*`, and VCAP netlink requests must name platform
  `spi7.0`; requests that name `lan9645x` are rejected. Tools and scripts
  that used the old names need updating, including the LED probe tool
  mentioned in section 9. The earlier entries in section 9 use the names
  of their time.
* **Cable test limits** (`ethtool --cable-test`): a powered link partner
  sends link pulses, which LinkMD reports as a failed test. The driver
  retries each pair up to 20 times, and a pair that never gets a quiet
  moment is left without a result; `ethtool` still exits 0. With a
  powered phone this happens often. The LAN8814 port with a phone gave
  results in only 1 of 8 runs on 2026-12-15. Yet the same test, driven by
  hand through MII ioctls with the same 100 ms wait, read the pairs as
  normal (terminated) in 4 of 5 runs. The reason for the difference is not
  known. The test is reliable on empty or unpowered cables. Fault
  distances use Microchip's `(DELTA_TIME - 22) × 0.8 m` and are clamped
  at 0 m, so an open at the jack reads 0 m.
* **Shared QSGMII serdes:** since 0076, SerDes 0 is set up again only
  when the port coming up is the only enabled one of `lan5`–`lan8`. A
  lane stuck out of sync can be recovered only by taking all four ports
  down, then bringing one up. The driver's lost-sync recovery
  (`phy_calibrate()` from link down) has never applied to QSGMII.
* **Rebinding the switch driver alone:** after unbinding and rebinding
  only `lan9645x-switch` (2026-12-15, kernel `v8-7`), the ports linked up
  and joined the bridge, with link interrupts delivered, but no traffic
  passed until the overlay was reloaded. Not investigated, and not known
  whether older kernels behave the same. The poe8 daemon always reloads
  the whole overlay instead.
* **Reboot hang while cloud-init runs:** every reboot requested while
  cloud-init's final stage (`cloud-final.service`) was still running (5
  of 5 seen on 2026-12-15) hung in systemd's stop phase, and the hardware
  watchdog, which systemd feeds, reset the board about 46 s later. The
  kernel stayed responsive and its shutdown never started. The exact
  cause was not found. cloud-init also misbehaved otherwise: in 26 boots
  its config stage never completed. With cloud-init disabled on the
  kernel command line (`cloud-init=disabled`), 20 reboots had no hang.
  Disable cloud-init once a board is provisioned.
* With the stock `bcm2711_defconfig` (`BRIDGE=m`), the LAN9645x driver
  cannot be enabled. This is by design; use the fragment.
* `pinctrl-microchip-sgpio` holds a raw spinlock in its IRQ-type path. That
  would be wrong over SPI, but SGPIO IRQs are not used on LAN9645x.
* The `refs/mchp/bsp` ref in the local repo holds the fetched Microchip
  history (BSP 2026.09) used for the original 3-way merges. The 2026.12
  update was merged from a separate checkout of the BSP. It can be deleted with
  `git update-ref -d refs/mchp/bsp`.
