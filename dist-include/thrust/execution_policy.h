#pragma once

namespace thrust {
  struct device_execution_policy {};
  struct host_execution_policy {};
  static device_execution_policy device;
  static host_execution_policy host;
  static device_execution_policy seq;
  static host_execution_policy par;
}
