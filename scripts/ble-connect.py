#!/usr/bin/env python3
"""Test-fixture reset: connect macOS to the advertising NEO65 BT1 once.

macOS stops auto-reconnecting to a BLE keyboard after some failed
reconnects. Experiments use this to start every run from the same host
state; it is not part of any fix. Exits 0 once connected.

Run with: nix-shell -p python311Packages.pyobjc-core \
  python311Packages.pyobjc-framework-CoreBluetooth --run 'python3 scripts/ble-connect.py'
"""
import sys
import time

from CoreBluetooth import CBCentralManager, CBManagerStatePoweredOn
from Foundation import NSDate, NSObject, NSRunLoop


class Delegate(NSObject):
    done = False

    def centralManagerDidUpdateState_(self, central):
        if central.state() == CBManagerStatePoweredOn:
            central.scanForPeripheralsWithServices_options_(None, None)

    def centralManager_didDiscoverPeripheral_advertisementData_RSSI_(self, central, peripheral, adv, rssi):
        name = peripheral.name() or adv.get("kCBAdvDataLocalName") or ""
        if name.startswith("NEO65") and not hasattr(self, "peripheral"):
            self.peripheral = peripheral
            central.stopScan()
            print(f"CONNECTING {name} {peripheral.identifier().UUIDString()}", flush=True)
            central.connectPeripheral_options_(peripheral, None)

    def centralManager_didConnectPeripheral_(self, central, peripheral):
        print(f"CONNECTED {peripheral.identifier().UUIDString()}", flush=True)
        self.done = True

    def centralManager_didFailToConnectPeripheral_error_(self, central, peripheral, error):
        print(f"FAILED {error}", flush=True)


delegate = Delegate.alloc().init()
manager = CBCentralManager.alloc().initWithDelegate_queue_(delegate, None)
deadline = time.time() + 10
while time.time() < deadline and not delegate.done:
    NSRunLoop.currentRunLoop().runUntilDate_(NSDate.dateWithTimeIntervalSinceNow_(0.25))
sys.exit(0 if delegate.done else 1)
