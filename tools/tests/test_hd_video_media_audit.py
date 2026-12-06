import importlib.util
import tempfile
import unittest
import wave
from pathlib import Path

SCRIPT = Path(__file__).resolve().parents[1] / "research" / "audit_hd_video_media.py"
SPEC = importlib.util.spec_from_file_location("audit_hd_video_media", SCRIPT)
MODULE = importlib.util.module_from_spec(SPEC)
assert SPEC.loader is not None
SPEC.loader.exec_module(MODULE)


class HdVideoMediaAuditTests(unittest.TestCase):
    def test_ffprobe_summary_identifies_audio_and_video_streams(self):
        parsed = {
            "format": {"format_name": "matroska,webm", "duration": "4.25", "bit_rate": "1200000"},
            "streams": [
                {"index": 0, "codec_type": "video", "codec_name": "vp9",
                 "width": 1920, "height": 1080, "r_frame_rate": "30/1",
                 "avg_frame_rate": "30/1", "duration": "4.25"},
                {"index": 1, "codec_type": "audio", "codec_name": "opus",
                 "sample_rate": "48000", "channels": 2, "channel_layout": "stereo",
                 "tags": {"language": "eng", "title": "Speech"}},
            ],
        }
        out = MODULE.summarize_ffprobe(parsed)
        self.assertEqual(out["status"], "PASS")
        self.assertEqual(out["format_name"], "matroska,webm")
        self.assertEqual(out["streams"][0]["codec_name"], "vp9")
        self.assertEqual(out["streams"][1]["codec_name"], "opus")
        self.assertEqual(out["streams"][1]["language"], "eng")
        self.assertEqual(out["streams"][1]["sample_rate_hz"], 48000)

    def test_wav_riff_format_and_duration_are_parsed(self):
        with tempfile.TemporaryDirectory() as temp:
            path = Path(temp) / "voice.wav"
            with wave.open(str(path), "wb") as w:
                w.setnchannels(2)
                w.setsampwidth(2)
                w.setframerate(44100)
                w.writeframes(b"\0\0\0\0" * 4410)
            out = MODULE.wav_info(path)
            self.assertTrue(out["valid_riff_wave"])
            self.assertEqual(out["channels"], 2)
            self.assertEqual(out["sample_rate_hz"], 44100)
            self.assertEqual(out["bits_per_sample"], 16)
            self.assertAlmostEqual(out["duration_seconds"], 0.1, places=5)

    def test_webm_magic_is_recognized_without_decoding(self):
        with tempfile.TemporaryDirectory() as temp:
            path = Path(temp) / "movie.webm"
            path.write_bytes(bytes.fromhex("1a45dfa3") + b"\x00" * 28)
            out = MODULE.sniff(path)
            self.assertEqual(out["container"], "WebM/EBML")


if __name__ == "__main__":
    unittest.main(verbosity=2)
