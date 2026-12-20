# Usage: python3 tools/port_fx.py <TapparSAW checkout> Source/DSP/FxSuite.h
# Regenerates the FX suite from TapparSAW's engine/Simd.h, Compressor.h and Effects.h.
import os, re, sys
here = os.path.dirname(os.path.abspath(__file__))
src = sys.argv[1]; out = sys.argv[2]
simd = open(src + '/engine/Simd.h').read()
comp = open(src + '/engine/Compressor.h').read()
eff  = open(src + '/engine/Effects.h').read()

def body(text):
    # everything between 'namespace engine {' and the final '} // namespace engine' (or last '}')
    s = text.index('namespace engine {') + len('namespace engine {')
    e = text.rindex('}')
    return text[s:e]

# --- SIMD: keep only the float lanes (F4) -------------------------------------------
def simd_part(block):
    keep = []
    for line in block.splitlines():
        if line.startswith('struct I4') or line.startswith('inline I4') or 'toFloat(I4' in line or 'toInt(F4' in line:
            continue
        if 'cpuRelax' in line or 'FlushDenormals' in line or line.strip().startswith('uint64_t old;') or line.strip().startswith('~FlushDenormals') or line.strip() == '};':
            continue
        keep.append(line)
    return '\n'.join(keep)

arm_s = simd.index('#if defined(__aarch64__)')
arm_ns = simd.index('namespace engine {', arm_s) + len('namespace engine {')
arm_end = simd.index('}\n#else')
x86_ns = simd.index('namespace engine {', arm_end) + len('namespace engine {')
x86_end = simd.index('}\n#endif')
simd_arm = simd_part(simd[arm_ns:arm_end])
simd_x86 = simd_part(simd[x86_ns:x86_end])

comp_b = body(comp)
eff_b = body(eff)

# --- Effects: the order helpers live in FxParams.h now --------------------------------
s = eff_b.index('enum Fx {')
e = eff_b.index('class Effects {')
eff_b = eff_b[:s] + 'constexpr int kNumFx13 = 6; // the effects that have a mix knob\n\n' + eff_b[e:]

old_sig = 'void process(float* L, float* R, int n, const Patch& p, double bpm) {\n        const float* v = p.v;'
assert old_sig in eff_b
eff_b = eff_b.replace(old_sig,
 '// Any length: runs in steps of at most kStepMax samples, as the original does.\n'
 '    void process(float* L, float* R, int n, const float* v, double bpm) {\n'
 '        for (int at = 0; at < n; at += kStepMax) processStep(L + at, R + at, std::min(kStepMax, n - at), v, bpm);\n'
 '    }\n'
 '    void processStep(float* L, float* R, int n, const float* v, double bpm) {')

# --- Jousimies' own additions hook in after each effect (Source/DSP/FxExtras.h) -----------
for old, new in [
    ('class Effects {\npublic:\n', "// Jousimies' own additions (FxExtras.h) are called after each effect: they are not part of TapparSAW's suite.\nstruct FxHooks { virtual ~FxHooks() = default; virtual void after(int effect, float* L, float* R, int n, const float* v, float mix) noexcept = 0; };\n\nclass Effects {\npublic:\n    FxHooks* hooks = nullptr;\n"),
    ('            if (mx[f] <= 0) continue;\n            switch (f) {', '            if (mx[f] <= 0) { if (hooks) hooks->after(f, L, R, n, v, 0); continue; }\n            switch (f) {'),
    ('                default: reverb(L, R, n, v[RvSize], v[RvDecay], v[RvDamp], v[RvAir], mx[f]);\n            }', '                default: reverb(L, R, n, v[RvSize], v[RvDecay], v[RvDamp], v[RvAir], mx[f]);\n            }\n            if (hooks) hooks->after(f, L, R, n, v, mx[f]);'),
]:
    assert old in eff_b, old
    eff_b = eff_b.replace(old, new, 1)

header = open(os.path.join(here, 'fx_header.txt')).read()
footer = open(os.path.join(here, 'fx_footer.txt')).read()
res = header
res += '#if defined(__aarch64__) || defined(_M_ARM64)\n#include <arm_neon.h>\nnamespace jousimies::dsp::fx {' + simd_arm + '\n}\n#else\n#include <emmintrin.h>\nnamespace jousimies::dsp::fx {' + simd_x86 + '\n}\n#endif\n\n'
res += 'namespace jousimies::dsp::fx {\n\nusing jousimies::dsp::fastTanh;\n'
res += '\n// =====================================================================================\n// Three-band compressor (TapparSAW engine/Compressor.h)\n// =====================================================================================\n'
res += comp_b
res += '\n// =====================================================================================\n// The effects (TapparSAW engine/Effects.h)\n// =====================================================================================\n'
res += eff_b
res += '\n} // namespace jousimies::dsp::fx\n'
res += footer
open(out, 'w').write(res)
