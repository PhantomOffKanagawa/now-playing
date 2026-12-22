#pragma once
#include "artpanel.h"
#include "esphome/components/http_request/update/http_request_update.h"

namespace esphome::artpanel {
// Only the public entity receives HA check commands. The internal HTTP entity
// still owns the manifest, install, signature checks and progress notifications.
class PanelUpdate : public update::UpdateEntity {
 public:
  void bind(ArtPanel *panel, http_request::HttpRequestUpdate *transport) {
    panel_ = panel;
    transport_ = transport;
    transport->add_on_state_callback([this]() {
      state_ = transport_->state;
      update_info_ = transport_->update_info;
      if (state_ == update::UPDATE_STATE_INSTALLING)
        panel_->check_status = "Installing";
      else if (state_ == update::UPDATE_STATE_AVAILABLE || state_ == update::UPDATE_STATE_NO_UPDATE) {
        if (update_info_.latest_version.empty())
          panel_->check_status = "Check failed: missing release version";
        else
          panel_->check_status = state_ == update::UPDATE_STATE_AVAILABLE ? "Available: " + update_info_.latest_version : "Up to date";
      }
      publish_state();
    });
  }
  void perform(bool force) override { transport_->perform(force); }
  void check() override { panel_->look_for_newer(); }
  std::string diagnostic() const {
    // On RP2040 the HTTP component defers reporting errors to the main loop.
    if (panel_->check_status == "Checking" && transport_->status_has_error())
      return "Check failed: could not fetch or read the firmware manifest";
    return panel_->check_status;
  }

 private:
  ArtPanel *panel_;
  http_request::HttpRequestUpdate *transport_;
};
}  // namespace esphome::artpanel
