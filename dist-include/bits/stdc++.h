#pragma once
// Stub for libstdc++'s omnibus header. Including the real bits/stdc++.h
// from the system pulls in headers that reference internal traits
// (__and_, __conditional_t, etc.) not provided by our shadow std/.
// Most code that includes <bits/stdc++.h> already imports the specific
// std headers it actually uses elsewhere (or relies on `using namespace
// std;`), so an empty stub is sufficient for parsing.
