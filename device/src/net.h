// BananaDeck — LAN client: UDP discovery + TCP JSON stream.
#pragma once

#include <string>

#include "model.h"

namespace bd {

class NetClient {
 public:
  NetClient(Shared& shared, std::string token, std::string manualHost);
  ~NetClient();
  void start();
  void stop();
  void requestRediscover();
  void sendClearNotify();
  void sendDemoNotify();

 private:
  struct Impl;
  Impl* impl_;
};

}  // namespace bd
