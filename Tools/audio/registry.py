"""Sound registry: generator functions register themselves with metadata for build and manifest."""

SOUNDS = {}


def snd(name, how, loop=False, family="misc", fade_out=0.008, fade_in=0.0015, lufs=None, peak_db=-1.0):
    """Register fn() -> array (mono 1-D or stereo (N,2)). Loops get no fades and are loudness-matched."""
    def deco(fn):
        SOUNDS[name] = dict(fn=fn, how=how, loop=loop, family=family, fade_out=fade_out,
                            fade_in=fade_in, lufs=lufs, peak_db=peak_db)
        return fn
    return deco
