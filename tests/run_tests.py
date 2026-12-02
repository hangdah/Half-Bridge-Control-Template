"""Run portable control regression and host application integration tests (GCC)."""
from pathlib import Path
import argparse
import hashlib
import json
import math
import re
import subprocess


ROOT = Path(__file__).resolve().parents[1]


def run(command):
    result = subprocess.run([str(v) for v in command], cwd=ROOT,
                            stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True)
    if result.stderr:
        print(result.stderr)
    if result.returncode:
        raise RuntimeError(f'Command failed ({result.returncode}): {command}\n{result.stdout}')
    return result.stdout


def structure_check():
    def code(path):
        return re.sub(r'//[^\n]*|/\*[\s\S]*?\*/', '', path.read_text(encoding='utf-8'))
    header_dir = ROOT / 'APP/APP_Libraries'
    headers = {path.name: path for path in (ROOT / 'APP').rglob('*.h')}
    assert all(path.parent == header_dir for path in headers.values()), 'Application headers must be in APP_Libraries'

    def layer(path):
        if path.suffix == '.c':
            return path.parent.name
        guard = re.search(r'#ifndef (\w+)', code(path)).group(1)
        for prefix, owner in (('APP_CONTROL_', 'control'), ('APP_BOARD_', 'board'),
                              ('APP_SERVICES_', 'services'), ('APP_CONFIG_', 'config')):
            if guard.startswith(prefix):
                return owner
        assert guard in ('APP_APP_INTERNAL_H_', 'APP_HALFBRIDGE_APP_H_'), path
        return 'app'

    def dependencies(path, visited=None):
        visited = set() if visited is None else visited
        if path in visited:
            return set()
        visited.add(path)
        names = set(re.findall(r'#include "([^"\n]+)"', code(path)))
        for name in list(names):
            if name in headers:
                names.update(dependencies(headers[name], visited))
        return names

    for path in (ROOT / 'APP').rglob('*.[ch]'):
        owner, text = layer(path), code(path)
        names = dependencies(path)
        owners = {layer(headers[name]) for name in names if name in headers}
        if owner == 'control':
            assert not re.search(r'DSP283|Regs\.|HalfBridgeController', text), path
            assert owners <= {'control'} and not any(name.startswith('DSP283') for name in names), path
        if owner == 'board':
            assert not re.search(r'GetHalfBridgeHandle|HalfBridgeController', text), path
            assert not owners.intersection({'app', 'control', 'services'}), path
        if owner == 'services':
            assert not owners.intersection({'app', 'control'}), path
    for path in (ROOT / 'APP').rglob('*.[ch]'):
        assert not re.search(r'GetHalfBridgeHandle|#include "function.h"', code(path)), path
    assert not list((ROOT / 'APP').glob('*.c')), 'Unmigrated source files remain'
    main = code(ROOT / 'main.c')
    calls = re.findall(r'\b(DINT|App_Init\(\)|App_Start\(\)|EINT|ERTM|App_Background\(\))', main)
    assert calls == ['DINT', 'App_Init()', 'App_Start()', 'EINT', 'ERTM', 'App_Background()']
    print('PASS: dependency boundaries, old-entry removal and main interrupt/startup order.')


def hardware_source_check():
    reference = json.loads((ROOT / 'tests/board_reference.json').read_text(encoding='utf-8'))

    def body(path, name):
        text = re.sub(r'//[^\n]*|/\*[\s\S]*?\*/', lambda m: ' ' * len(m.group()),
                      path.read_text(encoding='utf-8'))
        match = re.search(r'^(?:static )?(?:void|float|Uint16|DAC_Status) ' + name
                          + r'\([^;{}]*\)\s*\{', text, re.M)
        assert match, (path, name)
        start, pos, depth = match.end(), match.end(), 1
        while depth:
            depth += (text[pos] == '{') - (text[pos] == '}')
            pos += 1
        return text[start:pos - 1]

    for item in reference['functions']:
        text = body(ROOT / item['file'], item['function'])
        text = re.sub(r'PieVectTable\.\w+\s*=\s*(?:&\w+|handler)\s*;', 'BIND_VECTOR;', text)
        digest = hashlib.sha256(''.join(re.findall(r'\S+', text)).encode()).hexdigest()
        assert digest == item['sha256'], (item['file'], item['function'])
    reads = re.findall(r'AdcRegs\.ADCRESULT\d+', body(ROOT / 'APP/board/adc.c', 'ADC_ReadSamples'))
    assert reads == reference['adc_result_read_order'], reads
    print('PASS: 23 pre-refactor hardware/startup function bodies and ADC register read order.')


def compare_control(lines):
    expected = json.loads((ROOT / 'tests/control_reference.json').read_text(encoding='utf-8'))['trace']
    assert len(lines) == len(expected), (len(lines), len(expected))
    integers = {'C': {1, 2, 3, 4, 7}, 'S': {1, 2, 3, 4, 5, 6, 11, 12, 13, 15},
                'M': {1}, 'F': {1, 2, 3, 4, 5}, 'P': {1}}
    for number, (actual, reference) in enumerate(zip(lines, expected), 1):
        a, e = actual.split(), reference.split()
        assert len(a) == len(e) and a[0] == e[0], (number, actual, reference)
        for i in range(1, len(a)):
            if i in integers[e[0]]:
                match = int(a[i]) == int(e[i])
            else:
                match = math.isclose(float(a[i]), float(e[i]), rel_tol=1e-5, abs_tol=1e-6)
            assert match, (number, i, actual, reference)
    print(f'PASS: {len(expected)} independently captured pre-refactor regression records.')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--gcc', default='gcc')
    args = parser.parse_args()
    out = ROOT / 'Debug/checks/host'
    out.mkdir(parents=True, exist_ok=True)
    flags = [args.gcc, '-std=c99', '-O0', '-ffp-contract=off', '-Wall', '-Wextra',
             '-Wno-unknown-pragmas', '-Wno-unused-parameter',
             '-I' + str(ROOT / 'APP/APP_Libraries')]
    controls = sorted((ROOT / 'APP/control').glob('*.c'))
    defaults = ROOT / 'APP/config/app_defaults.c'
    trace = out / 'control_trace.exe'
    run(flags + [ROOT / 'tests/control_trace.c'] + controls + [defaults, '-o', trace])
    compare_control(run([trace]).splitlines())
    structure_check()
    hardware_source_check()
    app_sources = (sorted((ROOT / 'APP/app').glob('*.c'))
                   + sorted((ROOT / 'APP/services').glob('*.c')))
    spies = ['ADC_Values_Init', 'Control_Init', 'Process_Valley_Samples',
             'Process_Peak_Samples', 'Control_Loop_Compute', 'State_M', 'Control_Reset',
             'DacDebug_DataGet']
    for sci, dac in ((0, 0), (0, 1), (1, 0), (1, 1)):
        exe = out / f'app_{sci}{dac}.exe'
        wraps = spies + (['SCIA_Debug_Capture'] if sci else [])
        run(flags + ['-I' + str(ROOT / 'tests/stubs'), f'-DSCI_COMM_ENABLE={sci}',
                     f'-DDAC_DEBUG_ENABLE={dac}', ROOT / 'tests/app_integration.c']
            + app_sources + controls + [defaults]
            + ['-Wl,--wrap=' + name for name in wraps] + ['-o', exe])
        print(f'SCI={sci} DAC={dac}: ' + run([exe]).strip())


if __name__ == '__main__':
    main()
