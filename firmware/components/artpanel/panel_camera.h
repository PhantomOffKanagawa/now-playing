#pragma once
#include "esphome/components/camera/camera.h"
#include "panel_jpeg.h"
#include "panel.h"

namespace esphome::artpanel {
class PanelImage final : public camera::CameraImage {
 public:
  PanelJpeg jpg;
  size_t length=0;
  uint8_t *get_data_buffer() override { return jpg.data; }
  size_t get_data_length() override { return length; }
  bool was_requested_by(camera::CameraRequester who) const override { return who==camera::API_REQUESTER; }
};

class PanelReader final : public camera::CameraImageReader {
 public:
  void set_image(std::shared_ptr<camera::CameraImage> image) override { image_=std::move(image); offset_=0; }
  size_t available() const override { return image_?image_->get_data_length()-offset_:0; }
  uint8_t *peek_data_buffer() override { return image_->get_data_buffer()+offset_; }
  void consume_data(size_t count) override { offset_+=count; }
  void return_image() override { image_.reset(); }
 private:
  std::shared_ptr<camera::CameraImage> image_;
  size_t offset_=0;
};

class PanelCamera final : public camera::Camera {
 public:
  void set_panel(Panel *panel) { panel_=panel; }
  void add_listener(camera::CameraListener *listener) override { listeners_.push_back(listener); }
  camera::CameraImageReader *create_image_reader() override { return new PanelReader; }
  void request_image(camera::CameraRequester who) override { if (who==camera::API_REQUESTER) pending_=true; }
  void start_stream(camera::CameraRequester who) override { if (who==camera::API_REQUESTER) streaming_=true; }
  void stop_stream(camera::CameraRequester who) override { if (who==camera::API_REQUESTER) streaming_=false; }
  void loop() override {
    const uint32_t now=millis();
    if (!pending_ && !streaming_) {
      if (image_ && now-last_>4000) image_.reset();
      return;
    }
    if (now-last_<500 || (image_ && image_.use_count()>1)) return;
    if (!image_) image_=std::make_shared<PanelImage>();
    // Only the redacted framebuffer is safe to send to Home Assistant.
    image_->length=image_->jpg.encode(panel_->shown(), W*3);
    last_=now;
    if (!image_->length) return;
    pending_=false;
    for (auto *listener:listeners_) listener->on_camera_image(image_);
  }
 private:
  Panel *panel_=nullptr;
  std::vector<camera::CameraListener *> listeners_;
  std::shared_ptr<PanelImage> image_;
  uint32_t last_=0;
  bool pending_=false,streaming_=false;
};
}
