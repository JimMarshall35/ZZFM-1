#!/usr/bin/env python3
import argparse
from pathlib import Path
import wave
import json
import struct

args = None

class Sample:
    def get_c_type_from_num_bytes(self, num_bytes) -> str:
        if num_bytes == 1:
            return "uint8_t"
        if num_bytes == 2:
            return "int16_t"
        if num_bytes == 4:
            return "int32_t"
        assert False
        return "lol"

    def get_base_array_declaration(self, bytesPerSample: int, manifest_entry: dict):
        return f"const {self.get_c_type_from_num_bytes(bytesPerSample)} {manifest_entry["c_name"]}_Samples[{manifest_entry["c_name"]}_NumSamples]"
    
    def get_h_file_lines(self,
                         samples: list[int], 
                         samplerate: int, 
                         bytesPerSample: int, 
                         manifest_entry: dict) -> list[str]:
        return [
            f"/******************************************************************************",
            f"*  {manifest_entry["c_name"]}",
            f"******************************************************************************/",
            f"#define {manifest_entry["c_name"]}_NumSamples {len(samples)}",
            f"#define {manifest_entry["c_name"]}_SampleRate {samplerate}",
            f"#define {manifest_entry["c_name"]}_BytesPerSample {bytesPerSample}",
            f"extern {self.get_base_array_declaration(bytesPerSample, manifest_entry)};",
            "",
        ]

    def get_sample_array_contents_lines(self, samples: list[int], samples_per_row: int = 20) -> list[str]:
        lines = []
        line = []
        for s in samples:
            line.append(s)
            if len(line) >= samples_per_row:
                lines.append("    "+",".join([str(x) for x in line]) + ",")
                line = []
        if len(line) > 0:
            lines.append("    "+",".join([str(x) for x in line]) + ",")
            line = []
        return lines

    def get_c_file_lines(self,
                         samples: list[int], 
                         bytesPerSample: int, 
                         manifest_entry: dict) -> list[str]:
        return [
            f"/******************************************************************************",
            f"*  {manifest_entry["c_name"]}",
            f"******************************************************************************/",
            f"{self.get_base_array_declaration(bytesPerSample, manifest_entry)} = {{",
            *self.get_sample_array_contents_lines(samples),
            "};",
            ""
        ]

    def get_samples_array_entry_lines(self,
                                    manifest_entry: dict) -> list[str]:
        return [
            f"{{",
            f"    .bytesPerSample = {manifest_entry["c_name"]}_BytesPerSample,",
            f"    .name = \"{manifest_entry["display_name"]}\",",
            f"    .numSamples = {manifest_entry["c_name"]}_NumSamples,",
            f"    .pData = &{manifest_entry["c_name"]}_Samples[0],",
            f"    .sampleRate = {manifest_entry["c_name"]}_SampleRate"
            f"}},",
        ]
        pass

    def __init__(self, 
                 samples: list[int], 
                 samplerate: int, 
                 bytesPerSample: int, 
                 manifest_entry: dict):
        self.header_lines: list[str] = self.get_h_file_lines(samples, samplerate, bytesPerSample, manifest_entry)
        self.c_lines: list[str] = self.get_c_file_lines(samples, bytesPerSample, manifest_entry)
        self.sample_array_contents: list[str] = self.get_samples_array_entry_lines(manifest_entry)
        self.name = manifest_entry["c_name"]

def parse_args():
    parser = argparse.ArgumentParser()
    parser.add_argument("--wav", type=Path, help="Path to wav file manifest")
    parser.add_argument("--output_files_name", type=str, default="Samples", help="the name (minus file extension) that the output c ")
    parser.add_argument("--output_dir", type=Path, default="./", help="directory to output c and h files to")
    return parser.parse_args()


def unpack_samples(frames: bytes, bytesPerSample: int, nframes: int) -> list[int]:
    if bytesPerSample == 1:
        return [b - 128 for b in frames]
    elif bytesPerSample == 2:
        return list(struct.unpack(f"<{nframes}h", frames))
    elif bytesPerSample == 4:
        return list(struct.unpack(f"<{nframes}i", frames))
    return []

def create_files(sample_list: list[Sample]):
    output_c_path = args.output_dir / Path(f"{args.output_files_name}.c")
    output_h_path = args.output_dir / Path(f"{args.output_files_name}.h")
    with open(output_c_path, "w") as f:
        f.writelines([
            f"#include \"{args.output_files_name}.h\"",
            "// Generated with Wav2C.py\n\n",
            *[
                f"{line}\n" for samp in sample_list
                for line in samp.c_lines
            ],
            "const struct ZZSampleData gSampleDatas[NUM_SAMPLES] = \n",
            "{\n",
            *[
                f"    {line}\n" for samp in sample_list
                for line in samp.sample_array_contents
            ],
            "};\n"
        ])
    with open(output_h_path, "w") as f:
        f.writelines([
            f"#ifndef {args.output_files_name.upper()}_H\n",
            f"#define {args.output_files_name.upper()}_H\n",
            f"#include <stdint.h>\n",
            "\n",
            "// Generated with Wav2C.py\n\n",
            "struct ZZSampleData\n",
            "{\n",
            "     void* pData;\n",
            "     int numSamples;\n",
            "     int sampleRate;\n",
            "     int bytesPerSample;\n",
            "     char name[8];\n",
            "};\n\n",
            *[
                f"#define {s.name} {i}\n" for i, s in enumerate(sample_list)
            ],
            f"#define NUM_SAMPLES {len(sample_list)}\n\n",
            f"extern const struct ZZSampleData gSampleDatas[NUM_SAMPLES];\n\n",
            *[
                f"{line}\n" for samp in sample_list
                    for line in samp.header_lines
            ],
            "#endif\n"
        ])
        
#     void* pData;
#     int numSamples;
#     int sampleRate;
#     int bytesPerSample;
#     char name[8];
# };

def main():
    global args
    args = parse_args()
    manifest = {}
    with open(args.wav, 'r') as f:
        manifest = json.load(f)
    sample_list: list[Sample] = []
    num_bytes_written = 0
    for sample in manifest["samples"]:
        path = args.wav.parent / Path(sample["path"])
        r: list[int] = []
        with wave.open(str(path), "r") as wf:
            assert wf.getframerate() == int(sample["expected_samplerate"])
            bytesPerSample: int = wf.getsampwidth()
            assert wf.getsampwidth() == int(sample["expected_bytes_per_sample"])
            nframes: int = wf.getnframes()
            frames: bytes = wf.readframes(nframes)
            r = unpack_samples(frames, bytesPerSample, nframes)
            num_bytes_written += (nframes * bytesPerSample)
        sample_list.append(Sample(r, wf.getframerate(), bytesPerSample, sample))
    create_files(sample_list)
    print(f"written {num_bytes_written} bytes worth of samples to c files")

if __name__ == "__main__":
    main()