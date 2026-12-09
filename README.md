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
| Base | `rpi-6.18.y` @ `5958a3136819` (Linux 6.18.67). Originally developed on `16ae2649dcfa` (Linux 6.18.65) |
| Feature source | Microchip UNG BSP `bsp-6.18-2026.09` (Linux 6.18.36) + 2 local pre-patches |
| Branch | `mdh-linux-6.18.67`. The 6.18.65 series is preserved as tag `poe8-6.18.65-v1` (branch `mdh-linux-202612`) |
| Kernel release | `6.18.67-ipifonypoe-v8` |
| Work done | 2026-11-30 to 2026-12-04; rebased onto 6.18.67 on 2026-12-08 |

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
`cm4-poe8-linux/patches-6.18.67/`. They are the same as the commits on
`mdh-linux-6.18.67` after `5958a3136819`. Each commit message names the
Microchip BSP commits it came from. The hardware-verified series on
6.18.65 is kept in `cm4-poe8-linux/patches-6.18.65/` and as the annotated
tag `poe8-6.18.65-v1`.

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
| 0027 | net: dsa: lan9645x: fix use-after-free on teardown and system shutdown | Fixes BSP bugs found on hardware: the frame-preemption work was never stopped, and on reboot/poweroff `spi-bcm2835`'s shutdown removes the switch without `.teardown`. |
| 0033 | net: dsa: lan9645x: add `microchip,led-single-mode` | New port property for CuPHY single-LED mode, plus range checks on `microchip,led-drive-mode`. See section 3. |
| 0035 | net: phy: micrel: LAN8814 `microchip,led-enhanced-modes` | New PHY property: extended LED mode with a chosen Enhanced Mode per LED (EP5.0/EP5.1, AN4284). |
| 0039 | mfd: lan9645x-spi: remove the debugfs directory on unbind | Fixes a BSP bug found on hardware: `/sys/kernel/debug/lan9645x` (the `mem` register file) stayed behind after the driver was removed, so the next probe could not create it. |
| 0040 | net: phy: micrel: lan8814: unregister the PTP clock on remove | Fixes a bug found on hardware: the LAN8814 package PHC (`/dev/ptpN`) was never unregistered, so it outlived the PHYs. Also stops the BSP's autoneg-restart work on remove. Applies to LAN8842 too. |
| 0041 | net: dsa: lan9645x: drop the leaked port node references | Fixes a BSP bug found on hardware: every port node was pinned by an unused `fwnode_handle_get()`, so each overlay removal logged nine "expected refcount 1 instead of 2" errors and leaked the nodes. |
| 0042 | irqchip: lan9645x-oic: dispose of the IRQ mappings on unbind | Fixes a BSP bug found on hardware: each unbind left the domain's Linux IRQ numbers allocated (8 after the first removal, 3 after each later one). |
| 0044 | net: dsa: lan9645x: wait for the devlink release before overlay teardown | Fixes a race found on hardware: DSA's devlink instance dropped its reference on the switch device from an RCU work, sometimes after the overlay had been destroyed. That logged "expected refcount 1 instead of 2 ... ethernet-switch@1" and then a use-after-free (`refcount_t` and `kobject_get` warnings) in `devlink_release` (3 of 43 removals). Adds `devlink_release_barrier()` to the devlink core (release works move from `system_percpu_wq` to their own workqueue) and calls it in `lan9645x_remove()`. |
| 0046 | net: dsa: lan9645x: free the MDB and FDB entries on teardown | Fixes a BSP leak found on hardware: DSA drops the CPU port's host multicast entries ("Cleaning up multicast address") without calling `.port_mdb_del`, and the driver's teardown only destroyed its mutexes, so four 64-byte MDB entries leaked per overlay removal. Teardown now frees the MDB, PGID and FDB entry lists. |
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

### Microchip pre-patches (already in the BSP tree used as the source)

* *mdhardeman patch for cpu port queue lockup*: fixes a switch lockup
  when the CPU conduit port goes down with a frame queued towards the CPU.
  It is included in 0020.
* *Fixed data pointer increment in micrel phy lanphy_write_reg_data*:
  6.18.y stable already has the identical fix (`9447ddd8b924`). The two
  merged into a single `data++`, verified, in 0019.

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

## 3. Deliberate differences from the Microchip BSP

| Area | BSP | This tree | Reason |
|---|---|---|---|
| `skbuff.h`/`skbuff.c` | Carries an old "`skb_shinfo()->free`" patch | Not ported | Its rebase onto 6.18 undoes upstream's `skb_data_unref()` logic in `skb_release_data()`. Only the redundancy-info parts were taken. |
| switchdev | Adds `SWITCHDEV_PORT_ATTR_GET` + `switchdev_*attr_get*()` | Not ported | Only used by bridge CFM (not ported). |
| VCAP locking | per-instance `admin->lock` | stable's single `vctrl->lock` | Matches the 6.18.65 VCAP library. |
| `MCHP_MRP` Kconfig | no dependencies | `depends on BRIDGE=y \|\| BRIDGE=n`, `select AFI` | A built-in MRP library calls into the bridge and AFI. |
| `NET_DSA_MICROCHIP_LAN9645X` | | `+ depends on BRIDGE=y \|\| BRIDGE=n`, `HSR \|\| HSR=n` | Avoids link failures (it selects built-in MRP and calls exported HSR functions). |
| `NET_DSA_TAG_LAN9645X` | | `+ depends on BRIDGE \|\| BRIDGE=n`, `HSR \|\| HSR=n` | The tag driver calls into bridge and HSR. |
| `tag_lan9645x` | no `MODULE_DESCRIPTION` | added | modpost warning. |
| `lan9645x_serdes` | no `MODULE_DEVICE_TABLE` | added (0025) | Module was never autoloaded. |
| ethernet/microchip Makefile | `LAN966X_SWITCH_APPL` hook | dropped | Not relevant. |
| irqchip / MFD Kconfig, Makefile | spaces in `select`s, no EOF newline | tidied | |
| `drivers/phy/microchip/Makefile` | `:=` for each driver | `+=` | Lets more than one Microchip SerDes driver be enabled (the BSP already fixed this; kept). |
| CuPHY LED blink mode | `CUPHY_LED_CFG.LED_BLINK_MODE` never written (reset value 0, tri-color mode) | port property `microchip,led-single-mode` sets it to 2, single LED mode (0033) | Boards with one LED per jack: tri-color mode spreads link speed across two LEDs. |
| LAN8814 LED configuration | only `micrel,led-mode` (EP5.0 bit 6) | `microchip,led-enhanced-modes = <led1 led2>` also selects each LED's Enhanced Mode in EP5.1 (0035) | The board needs link/activity on one pin, which the strap modes do not give. |
| `microchip,led-drive-mode` | CuPHY index and drive value used unchecked | index ≥ 5 or reserved drive value 2 is rejected with a warning (0033) | A bad index wrote to the wrong register. |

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
VCAP/AFI/MRP. The MFD uses its own regmap bus, so `regmap-spi` is not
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

To reproduce the series on a fresh `rpi-6.18.y` checkout at `5958a3136819`:
`git am ../patches-6.18.67/00*.patch`. For the original 6.18.65 series,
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
pending. Record them here when they are in.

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

**Not yet done:** full runtime testing of the switch features, and
building each commit on its own (bisectability). `dt_binding_check` was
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
  Microchip user space. Revisit if a later Microchip BSP renumbers it.
  HSR is disabled in hardware on the PoE8's LAN96459 SKU (`hsr_dis=1`), so
  nothing on this board uses it today.
* **UAPI not allocated upstream:** `SO_REDUNDANCY`/`SCM_REDUNDANCY` = 85,
  `IFLA_BRIDGE_MRP_START_TEST_BEST_MAC`, and `best_mac` in
  `struct br_mrp_start_test`. User space that uses these (Microchip's
  ptp4l/MRP tools) is tied to this kernel. `DSA_TAG_PROTO_LAN9645X` = 30
  is likewise not allocated upstream.
* **Errors in the BSP binding docs:** the `microchip,lan9645x-switch` and
  `microchip,lan9645x` examples use the removed `LAN9645X_CU()` macro and
  `reg = <0>` for MIIM nodes (see section 6).
* With the stock `bcm2711_defconfig` (`BRIDGE=m`), the LAN9645x driver
  cannot be enabled. This is by design; use the fragment.
* `pinctrl-microchip-sgpio` holds a raw spinlock in its IRQ-type path. That
  would be wrong over SPI, but SGPIO IRQs are not used on LAN9645x.
* The `refs/mchp/bsp` ref in the local repo holds the fetched Microchip
  history used for the 3-way merges. It can be deleted with
  `git update-ref -d refs/mchp/bsp`.
