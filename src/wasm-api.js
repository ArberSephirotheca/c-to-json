// Emscripten --post-js for the browser build: the marshalling half of the
// entry point declared in src/Library.h.
//
// It lives here rather than in the caller because the alternative is every
// consumer writing the same four lines of pointer arithmetic against an ABI
// that is this repository's to change. `Module.ctjRun(request)` is the whole
// interface; nothing above it needs to know that a result is a heap pointer.
//
// The payload is not JSON-encoded on the way out. A five-line kernel dumps
// several megabytes, and quoting that into a string to hand it back would
// cost more than the parse that produced it -- so bytes come back as bytes
// and only the status and diagnostics are encoded.
Module['ctjRun'] = function (request) {
  var json = JSON.stringify(request || {});
  var size = Module['lengthBytesUTF8'](json) + 1;
  var buf = Module['_malloc'](size);
  if (!buf) throw new Error('c-to-json: out of memory');
  var result;
  try {
    Module['stringToUTF8'](json, buf, size);
    result = Module['_ctj_run'](buf);
  } finally {
    Module['_free'](buf);
  }
  if (!result) throw new Error('c-to-json: out of memory');
  try {
    var dataPtr = Module['_ctj_result_data'](result);
    var dataLen = Module['_ctj_result_size'](result);
    return {
      status: Module['_ctj_result_status'](result),
      diagnostics: JSON.parse(
        Module['UTF8ToString'](Module['_ctj_result_diagnostics'](result))),
      // A copy, deliberately: the next call frees this buffer, and any call
      // at all can grow the heap and leave a view pointing at a detached
      // ArrayBuffer.
      data: dataLen
        ? Module['HEAPU8'].slice(dataPtr, dataPtr + dataLen)
        : new Uint8Array(0)
    };
  } finally {
    Module['_ctj_result_free'](result);
  }
};

// The reference decoder for the event stream EventBackend writes, and the
// reason the format has one owner: a consumer that reimplements this is a
// second copy of a spec that lives in src/EventBackend.h.
//
// One pass, no recursion. The AST nests deeply enough that the wasm side
// needs an 8MB stack for it, so the walk here keeps its own.
Module['ctjDecodeEvents'] = function (bytes) {
  // The sections are laid out so a consumer can view them as typed arrays
  // without copying, which needs the stream itself to start 8-aligned.
  // ctjRun always hands back a fresh buffer at offset 0; a caller passing a
  // view into something else might not.
  if (bytes.byteOffset % 8) bytes = bytes.slice();
  var buf = bytes.buffer;
  var base = bytes.byteOffset;
  var head = new DataView(buf, base, 64);
  if (head.getUint32(0, true) !== 0x454a5443) // "CTJE", little-endian
    throw new Error('c-to-json: not an event stream');
  var version = head.getUint32(4, true);
  if (version !== 1)
    throw new Error('c-to-json: event stream version ' + version +
                    ', expected 1');
  var u32 = function (at) { return head.getUint32(at, true); };
  var tagCount = u32(8), numCount = u32(16), strCount = u32(20),
      keyCount = u32(24), keyIdWidth = u32(28), asciiOnly = u32(32);

  var tags = new Uint8Array(buf, base + u32(36), tagCount);
  var keyRefs = keyIdWidth === 1
    ? new Uint8Array(buf, base + u32(40), u32(12))
    : new Uint16Array(buf, base + u32(40), u32(12));
  var nums = new Float64Array(buf, base + u32(44), numCount);
  var strSpans = new Uint32Array(buf, base + u32(48), strCount * 2);
  var strBlobOff = base + u32(52);
  var keySpans = new Uint32Array(buf, base + u32(56), keyCount * 2);
  var keyBlobOff = base + u32(60);

  var decoder = new TextDecoder();
  var span = function (blobOff, spans, i) {
    return decoder.decode(
      new Uint8Array(buf, blobOff + spans[i * 2], spans[i * 2 + 1]));
  };

  // Key spellings are few and reused everywhere, so they are worth decoding
  // once up front; values are not, and are taken as they are met.
  var keys = new Array(keyCount);
  for (var k = 0; k < keyCount; k++) keys[k] = span(keyBlobOff, keySpans, k);

  // The fast path: with every byte of the blob below 0x80, a byte offset is
  // also a UTF-16 index, so one decode plus substring beats one decode per
  // string. substring hands back a slice rather than a copy.
  var blob = asciiOnly
    ? decoder.decode(new Uint8Array(buf, strBlobOff,
                                    strCount ? strSpans[(strCount - 1) * 2] +
                                               strSpans[(strCount - 1) * 2 + 1]
                                             : 0))
    : null;
  var str = blob !== null
    ? function (off, len) { return blob.substring(off, off + len); }
    : function (off, len) {
        return decoder.decode(new Uint8Array(buf, strBlobOff + off, len));
      };

  // One pass, no recursion: the AST nests deeply enough that the wasm side
  // needs an 8MB stack for it, so the walk keeps its own.
  //
  // Written as a chain rather than a switch with a place() helper, which is
  // the same code and 32% slower here (139ms against 95ms on a 780k-tag
  // stream). This runs once per page in the regime it was built for, so it
  // never gets optimised -- what the interpreter does with it is the whole
  // cost, and a call per event is not free there.
  var tagCount_ = tagCount;
  var root;
  var container;          // undefined until the first container opens
  var key = null;
  var stack = [];
  var ni = 0, si = 0, ki = 0;
  for (var ti = 0; ti < tagCount_; ti++) {
    var t = tags[ti];
    var v;
    if (t === 10) { key = keys[keyRefs[ki++]]; continue; }
    if (t === 7 || t === 9) { container = stack.pop(); continue; }
    if (t === 8) v = {};
    else if (t === 6) v = [];
    else if (t === 5) {
      var off = strSpans[si * 2], len = strSpans[si * 2 + 1];
      si++;
      v = str(off, len);
    }
    else if (t === 3 || t === 4) v = nums[ni++];
    else if (t === 2) v = true;
    else if (t === 1) v = false;
    else if (t === 0) v = null;
    else throw new Error('c-to-json: unknown event tag ' + t);

    if (container === undefined) root = v;
    else if (key !== null) { container[key] = v; key = null; }
    else container.push(v);

    if (t === 8 || t === 6) { stack.push(container); container = v; }
  }
  return root;
};

// The event stream and its decoder as one call, which is how a caller that
// wants an object graph should ask for it.
Module['ctjRunGraph'] = function (request) {
  var req = Object.assign({}, request || {});
  req.format = 'events';
  var r = Module['ctjRun'](req);
  return {
    status: r.status,
    diagnostics: r.diagnostics,
    value: r.data.length ? Module['ctjDecodeEvents'](r.data) : undefined
  };
};
