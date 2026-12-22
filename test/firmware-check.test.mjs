import { it } from 'node:test';
import assert from 'node:assert/strict';
import { execFileSync } from 'node:child_process';
import { copyFileSync, mkdirSync, mkdtempSync, readFileSync, rmSync, writeFileSync } from 'node:fs';
import { tmpdir } from 'node:os';
import { join } from 'node:path';

const yaml = new URL('../firmware/panel.yaml', import.meta.url);

it('exposes one Update entity and sends the button through its native check', () => {
  const source = readFileSync(yaml, 'utf8');
  assert.match(source, /platform: artpanel, id: firmware_update, name: Update, panel: np, transport: newer/);
  assert.match(source, /platform: http_request, id: newer, internal: true/);
  assert.match(source, /name: Check for updates,.*id\(firmware_update\).check\(\)/);
  assert.match(source, /name: Firmware check,.*id\(firmware_update\).diagnostic\(\)/);
});

it('checks without installing, reports failures and mirrors recovery and install progress', () => {
  const dir = mkdtempSync(join(tmpdir(), 'panel-update-'));
  try {
    // Exercise the production adapter with just the ESPHome interface it uses.
    copyFileSync(new URL('components/artpanel/panel_update.h', yaml), join(dir, 'panel_update.h'));
    writeFileSync(join(dir, 'artpanel.h'), '');
    const http = join(dir, 'esphome/components/http_request/update');
    mkdirSync(http, { recursive: true });
    writeFileSync(join(http, 'http_request_update.h'), '');
    const exe = join(dir, 'check');
    execFileSync('c++', ['-std=c++17', '-I', dir, '-x', 'c++', '-', '-o', exe], { input: `
#include <cassert>
#include <functional>
#include <string>
namespace esphome::update {
enum State { UPDATE_STATE_UNKNOWN, UPDATE_STATE_NO_UPDATE, UPDATE_STATE_AVAILABLE, UPDATE_STATE_INSTALLING };
struct Info { std::string latest_version; int progress = 0; };
struct UpdateEntity {
  State state_ = UPDATE_STATE_UNKNOWN;
  Info update_info_;
  int publications = 0;
  void publish_state() { ++publications; }
  virtual void check() = 0;
  virtual void perform(bool) = 0;
};
}
namespace esphome::http_request {
struct HttpRequestUpdate {
  update::State state = update::UPDATE_STATE_UNKNOWN;
  update::Info update_info;
  bool error = false, installed = false;
  bool status_has_error() { return error; }
  std::function<void()> publish;
  void add_on_state_callback(std::function<void()> f) { publish = f; }
  void perform(bool force) { assert(!force); installed = true; }
};
}
namespace esphome::artpanel {
struct ArtPanel {
  std::string check_status;
  void look_for_newer() { check_status = "Checking"; }
};
}
#include "panel_update.h"
int main() {
  using namespace esphome;
  artpanel::ArtPanel panel;
  http_request::HttpRequestUpdate http;
  artpanel::PanelUpdate entity;
  entity.bind(&panel, &http);
  entity.check();
  assert(entity.diagnostic() == "Checking");
  http.error = true;
  assert(entity.diagnostic().find("Check failed") == 0);
  assert(entity.publications == 0);
  entity.check();
  http.error = false;
  http.state = update::UPDATE_STATE_NO_UPDATE;
  http.publish();
  assert(entity.diagnostic().find("Check failed") == 0);
  http.update_info.latest_version = "1.0.0";
  http.publish();
  assert(entity.diagnostic() == "Up to date");
  http.state = update::UPDATE_STATE_AVAILABLE;
  http.update_info.latest_version = "1.0.1";
  http.publish();
  assert(entity.diagnostic() == "Available: 1.0.1" && !http.installed);
  entity.perform(false);
  assert(http.installed);
  http.state = update::UPDATE_STATE_INSTALLING;
  http.update_info.progress = 42;
  http.publish();
  assert(entity.state_ == http.state && entity.update_info_.progress == 42 && entity.publications == 4);
}
` });
    execFileSync(exe);
  } finally { rmSync(dir, { recursive: true, force: true }); }
});
