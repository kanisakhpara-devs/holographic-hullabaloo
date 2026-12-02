FPS = 30
MIN_HOLD_FRAMES = 2

_MAP = {}

def _set(chars, v):
    for c in chars:
        _MAP[c] = v

_set("pbm", "closed")
_set("fv", "fv")
_set("iɪeɛAᵻjE", "ee")
_set("uʊwW", "oo")
_set("ʃʒʧʤ", "oo")
_set("oɔɒOQY", "oh")
_set("aɑʌɐəæɜɚᵊIh", "ah")
_set("θð", "ee")
_set("tdsznlɹrkgɡŋɾʔT", None)
_set("PBM", "closed")
_set("FV", "fv")

IGNORE = set("ˈˌːˑ.,!?;:'\"-()[]\u2026\u2014\u2013")

def phoneme_to_viseme(ph: str):
    if ph in _MAP:
        return _MAP[ph]
    if ph in IGNORE or not ph.strip():
        return None
    return "ah"

def build_timeline(phonemes, duration_s: float, fps: int = FPS, times=None):
    if duration_s <= 0 or not phonemes:
        return [(0.0, "closed")]
    if times is not None and len(times) == len(phonemes):
        pairs = list(zip(phonemes, times))
    else:
        timed = [p for p in phonemes if p == " " or p not in IGNORE]
        step = duration_s / max(1, len(timed))
        pairs, i = [], 0
        for p in phonemes:
            if p == " " or p not in IGNORE:
                pairs.append((p, i * step))
                i += 1
    end_frame = max(1, round(duration_s * fps))

    events = []
    for p, t in pairs:
        f = min(end_frame - 1, max(0, round(t * fps)))
        if p == " ":
            events.append((f, "closed", True))
            continue
        v = phoneme_to_viseme(p)
        if v is not None:
            events.append((f, v, False))

    out = [(0, "closed", True)]
    for f, v, gap in events:
        lf, lv, lgap = out[-1]
        if v == lv:
            continue
        min_f = lf + (1 if lgap else MIN_HOLD_FRAMES)
        if f < min_f:
            if f == lf and not lgap and not gap:
                out[-1] = (lf, v, False)
                continue
            if gap:
                continue
            f = min_f
            if f >= end_frame:
                continue
        out.append((f, v, gap))
    if out[-1][1] != "closed":
        f = max(end_frame, out[-1][0] + MIN_HOLD_FRAMES)
        out.append((f, "closed", True))
    return [(f / fps, v) for f, v, _ in out]

def text_to_fake_phonemes(text: str):
    return [c if c.isalpha() else " " for c in text.lower() if c.isalpha() or c == " "]
