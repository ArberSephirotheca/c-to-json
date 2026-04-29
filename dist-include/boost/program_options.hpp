#pragma once
// Stub. ge-spmm-cuda's util.hpp includes this but only references
// `po::*` symbols inside commented-out parseArgs() code, so the include
// just needs to resolve.
namespace boost {
namespace program_options {}
}
namespace po = boost::program_options;
