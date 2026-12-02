from dataclasses import dataclass, field
from typing import AsyncIterator, List, Optional

class STT:
    def transcribe(self, audio: bytes) -> str: ...

class LLM:
    last_done_reason: Optional[str] = None

    def chat(self, system: str, history: list, user: str, options: Optional[dict] = None) -> str:
        raise NotImplementedError

    async def stream(self, system: str, history: list, user: str,
                     options: Optional[dict] = None) -> AsyncIterator[str]:
        import asyncio
        text = await asyncio.to_thread(self.chat, system, history, user, options)
        self.last_done_reason = "stop"
        yield text

    async def warm(self):
        pass

@dataclass
class Speech:
    audio: bytes
    sample_rate: int
    duration_s: float
    phonemes: List[str] = field(default_factory=list)
    times: Optional[List[float]] = None
    word_times: Optional[List[float]] = None

class TTS:
    def speak(self, text: str, voice: str, speed: float) -> Speech: ...

class AudioOut:
    output_latency_s: float = 0.0

    def play(self, pcm: bytes, sample_rate: int): ...
    def stop(self): ...

class NullAudioOut(AudioOut):
    def __init__(self):
        self.played, self.stops = [], 0

    def play(self, pcm, sample_rate):
        self.played.append(len(pcm))

    def stop(self):
        self.stops += 1
