"""Build current firmware with the existing TI options, without generated makefiles."""
import argparse
from pathlib import Path
import subprocess
import sys


def main():
    root = Path(__file__).resolve().parents[1]
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--source-root', type=Path, default=root)
    parser.add_argument('--label', default='target')
    parser.add_argument('--tool-root', type=Path,
                        default=Path('D:/apps/ccstudio/ccs/tools/compiler/ti-cgt-c2000_22.6.1.LTS'))
    parser.add_argument('--device-support-root', type=Path,
                        default=Path('D:/AAAstudy/DSPF28335_Program/DSP2833x_Libraries'))
    parser.add_argument('--define', action='append', default=[])
    args = parser.parse_args()
    src = args.source_root.resolve()
    out = root / 'Debug/checks' / args.label
    out.mkdir(parents=True, exist_ok=True)
    compiler = args.tool_root / 'bin/cl2000.exe'
    if not compiler.is_file():
        parser.error('TI compiler missing; supply --tool-root.')
    flags = ['-v28', '-ml', '-mt', '--float_support=fpu32', '-g',
             '--diag_warning=225', '--diag_wrap=off', '--display_error_number', '--abi=coffabi']
    includes = [src, src / 'APP/APP_Libraries',
                args.device_support_root / 'DSP2833x_common/include',
                args.device_support_root / 'DSP2833x_headers/include',
                args.tool_root / 'include']
    compile_flags = flags + ['--include_path=' + str(p) for p in includes if p.is_dir()]
    compile_flags += ['--define=' + value for value in args.define]
    sources = ([src / 'main.c'] + sorted((src / 'APP').rglob('*.c'))
               + sorted((src / 'DSP2833x_Librsries').glob('*.c'))
               + sorted((src / 'DSP2833x_Librsries').glob('*.asm')))
    logs, objects = [], []

    def run(command, description):
        result = subprocess.run([str(v) for v in command], cwd=out,
                                stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
        output = result.stdout.decode('utf-8', errors='replace')
        logs.append(description + '\n' + output)
        (out / 'build.log').write_text('\n'.join(logs), encoding='utf-8')
        if result.returncode:
            print(output)
            raise SystemExit(result.returncode)

    for source in sources:
        objdir = out / source.parent.relative_to(src)
        objdir.mkdir(parents=True, exist_ok=True)
        run([compiler] + compile_flags + ['--preproc_with_compile',
             '--obj_directory=' + str(objdir), source], str(source.relative_to(src)))
        objects.append(objdir / (source.stem + '.obj'))
    run([compiler] + flags + ['-z', '-m' + str(out / 'firmware.map'),
        '--stack_size=0x300', '--warn_sections', '-i' + str(args.tool_root / 'lib'),
        '-i' + str(args.tool_root / 'include'), '--reread_libs',
        '--xml_link_info=' + str(out / 'linkInfo.xml'), '--rom_model',
        '-o', out / 'firmware.out'] + objects + [
        src / 'DSP2833x_Librsries/DSP2833x_Headers_nonBIOS.cmd',
        src / 'DSP2833x_Librsries/F28335.cmd', src / 'DSP2833x_Librsries/IQmath.lib',
        '-lrts2800_fpu32.lib'], 'LINK')
    diagnostics = [line for log in logs for line in log.splitlines()
                   if any(word in line.lower() for word in ('warning', 'error', 'remark'))]
    print(f'{args.label}: {len(sources)} sources compiled and linked; {len(diagnostics)} diagnostics.')
    if diagnostics:
        print('\n'.join(diagnostics))
        return 1
    return 0


if __name__ == '__main__':
    sys.exit(main())
