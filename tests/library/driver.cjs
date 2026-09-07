// Runs a list of steps against the web build's module in one node process,
// and prints one JSON result per step. The module costs about a second to
// instantiate, so the whole suite shares a single run rather than paying it
// per assertion; keeping the assertions in pytest is what makes the payloads
// stay here (a step reports a length and a digest, never six megabytes).
//
//   node driver.cjs <c-to-json.js> < steps.json
//
// Steps:
//   {"op":"write","path":...,"text":...}              into MEMFS
//   {"op":"ctjRun","name":...,"request":{...},
//    "names":[...]}                                   the byte entry point
//   {"op":"ctjRunGraph","name":...,"request":{...},
//    "names":[...],"compareWithJson":true}            event stream + decode
//   {"op":"callMain","name":...,"args":[...],
//    "out":...}                                       the older path
'use strict';
const assert = require('assert');
const crypto = require('crypto');
const path = require('path');

const modulePath = path.resolve(process.argv[2]);
const createCToJSON = require(modulePath);

function readStdin() {
  return require('fs').readFileSync(0, 'utf8');
}

// Top-level declarations of the given names, so a test can assert what
// reached the dump without the dump crossing the process boundary.
function countNames(program, names) {
  if (!names || !names.length) return undefined;
  const found = {};
  for (const name of names) found[name] = 0;
  for (const decl of program.inner || [])
    if (Object.prototype.hasOwnProperty.call(found, decl.name)) found[decl.name] += 1;
  return found;
}

function parse(bytes) {
  return JSON.parse(Buffer.from(bytes).toString('utf8'));
}

// The bytes are not always JSON -- a --cbor step asks for none of this -- so
// the payload is only parsed when a step actually names something to find.
function countNamesIn(bytes, names) {
  if (!names || !names.length) return undefined;
  return countNames(parse(bytes), names);
}

function digest(bytes) {
  return crypto.createHash('sha256').update(Buffer.from(bytes)).digest('hex');
}

// Enough to tell a wire format apart: JSON opens with '{', CBOR with a map
// header byte.
function head(bytes) {
  return Buffer.from(bytes).subarray(0, 4).toString('hex');
}

(async () => {
  const steps = JSON.parse(readStdin());
  // The module writes nothing to the console of its own accord here: a
  // diagnostic that reached stderr would mean the collector missed it.
  const stderr = [];
  const Module = await createCToJSON({
    print: (s) => stderr.push(s),
    printErr: (s) => stderr.push(s),
    // The .data sits next to the .js, which is not the working directory.
    locateFile: (f) => path.join(path.dirname(modulePath), f),
  });

  const results = [];
  for (const step of steps) {
    if (step.op === 'write') {
      Module.FS.writeFile(step.path, step.text);
      continue;
    }
    if (step.op === 'ctjRun') {
      let r;
      try {
        r = Module.ctjRun(step.request);
      } catch (e) {
        results.push({name: step.name, threw: String(e)});
        continue;
      }
      results.push({
        name: step.name,
        status: r.status,
        size: r.data.length,
        sha: digest(r.data),
        head: head(r.data),
        diagnostics: r.diagnostics,
        found: r.status === 0 ? countNamesIn(r.data, step.names) : undefined,
      });
      continue;
    }
    if (step.op === 'ctjRunGraph') {
      let r;
      try {
        r = Module.ctjRunGraph(step.request);
      } catch (e) {
        results.push({name: step.name, threw: String(e)});
        continue;
      }
      const out = {
        name: step.name,
        status: r.status,
        diagnostics: r.diagnostics,
        hasValue: r.value !== undefined,
      };
      if (r.value !== undefined) {
        out.rootKind = r.value.kind;
        out.decls = (r.value.inner || []).length;
        out.found = countNames(r.value, step.names);
      }
      // The claim that makes this a backend and not a second dumper: the
      // decoded graph is what the JSON path parses to. Ids are node addresses
      // and differ per call, so a step asking for this must not set printId.
      if (step.compareWithJson) {
        const parsed = parse(Module.ctjRun(step.request).data);
        try {
          assert.deepStrictEqual(r.value, parsed);
          out.equalsJson = true;
        } catch (e) {
          out.equalsJson = false;
          out.difference = String(e.message).slice(0, 400);
        }
      }
      results.push(out);
      continue;
    }
    if (step.op === 'callMain') {
      try {
        const status = Module.callMain(step.args);
        const data = Module.FS.readFile(step.out);
        results.push({
          name: step.name,
          status,
          size: data.length,
          sha: digest(data),
          head: head(data),
          found: countNamesIn(data, step.names),
        });
      } catch (e) {
        results.push({name: step.name, threw: String(e)});
      }
      continue;
    }
    throw new Error('unknown step: ' + step.op);
  }
  process.stdout.write(JSON.stringify({results, stderr}));
})();
