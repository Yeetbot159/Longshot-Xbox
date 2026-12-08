#!/usr/bin/env python3
"""Shrink a BFRES v10 model's geometry, or check that one is structurally sound.

    python optimise_model.py [--check] [--keep-lods N] [--cell UNITS] [--identity] IN.bfres [OUT.bfres]

    --check            parse and validate only: write nothing, say how it is
    --keep-lods N      keep the first N levels of detail per shape (0 = all, the default)
    --cell UNITS       weld vertices closer than UNITS on a position grid (lossy; 0 = off)
    --identity         re-pack without changing anything; the output must be byte-identical to the
                       input (a self-test of the tool against a real file)

Every output is validated before it is written: `bfres_model.Bfres.validate` re-parses it and checks
the invariants the game's loader and mesh code need (the four pointer/size consistencies described in
bfres_model.py's docstring, the relocation table's section/value agreement, every LOD's index values
inside its own vertex run, submesh ranges tiling its index buffer, and the dictionaries naming every
shape).  A file that would not pass is refused: no output file is written, and the exit status is 1.

The input is validated the same way and refused if it does not pass, so a damaged dump is never
turned into another damaged file.

Exit status: 0 done or valid, 1 refused/invalid, 2 usage.
"""
import argparse
import sys

import bfres_model


def optimise_bytes(data, keep_lods=0, cell=0.0, identity=False):
    """An optimised (or identity re-packed) model, validated.  Raises BfresError to refuse."""
    model = bfres_model.Bfres(data)
    problems = model.validate()
    if problems:
        raise bfres_model.BfresError('the input is not a sound model: %s' % '; '.join(problems[:5]))
    plans = bfres_model.plan_reduce(model, keep_lods=keep_lods, cell=cell)
    out = model.rebuild(plans, identity=identity)
    if identity and out != data:
        raise bfres_model.BfresError('an unchanged re-pack is not byte-identical to the input')
    problems = bfres_model.Bfres(out).validate()
    if problems:
        raise bfres_model.BfresError('refusing a broken output: %s' % '; '.join(problems[:5]))
    return out


def report(before, after):
    a, b = before.summary(), after.summary()
    saved = len(before.data) - len(after.data)
    print('  %d -> %d bytes (%.1f%%, %d saved); GPU %d -> %d; vertices %d -> %d; indices %d -> %d; '
          'meshes %d -> %d' %
          (len(before.data), len(after.data), 100.0 * len(after.data) / len(before.data), saved,
           a['gpu_bytes'], b['gpu_bytes'], a['vertices'], b['vertices'], a['indices'], b['indices'],
           a['meshes'], b['meshes']))


def main(argv=None):
    parser = argparse.ArgumentParser(
        prog='optimise_model.py', description='Shrink a BFRES v10 model\'s geometry, validated.',
        formatter_class=argparse.RawDescriptionHelpFormatter, epilog=__doc__)
    parser.add_argument('model', help='the model to read (.bfres)')
    parser.add_argument('out', nargs='?', help='where to write the optimised model (.bfres)')
    parser.add_argument('--check', action='store_true', help='validate only, write nothing')
    parser.add_argument('--keep-lods', type=int, default=0, metavar='N',
                        help='keep the first N levels of detail per shape (0 = all)')
    parser.add_argument('--cell', type=float, default=0.0, metavar='UNITS',
                        help='weld vertices closer than UNITS (lossy; 0 = off)')
    parser.add_argument('--identity', action='store_true',
                        help='re-pack unchanged and require a byte-identical result (a self-test)')
    parser.add_argument('--stats', action='store_true', help='print the before/after numbers')
    args = parser.parse_args(argv)
    if args.out and args.check:
        parser.error('--check writes nothing: give no output file')
    if args.identity and (args.keep_lods or args.cell):
        parser.error('--identity re-packs unchanged: leave the reduction options out')

    try:
        data = open(args.model, 'rb').read()
    except OSError as error:
        print('cannot read %s: %s' % (args.model, error), file=sys.stderr)
        return 2
    try:
        model = bfres_model.Bfres(data)
    except bfres_model.BfresError as error:
        print('refused %s: %s' % (args.model, error), file=sys.stderr)
        return 1
    problems = model.validate()
    if problems:
        print('refused %s: %d structural problems' % (args.model, len(problems)), file=sys.stderr)
        for problem in problems[:40]:
            print('   ' + problem, file=sys.stderr)
        return 1
    s = model.summary()
    print('%s: %d bytes (GPU %d), %d shapes, %d meshes, %d vertices, %d indices, %d relocation slots'
          % (args.model, s['file_bytes'], s['gpu_bytes'], s['shapes'], s['meshes'], s['vertices'],
             s['indices'], s['relocation_slots']))
    if args.check:
        print('  valid')
        return 0
    try:
        out = optimise_bytes(data, keep_lods=args.keep_lods, cell=args.cell, identity=args.identity)
        after = bfres_model.Bfres(out)
    except bfres_model.BfresError as error:
        print('refused: %s' % error, file=sys.stderr)
        return 1
    if args.stats:
        report(model, after)
    if args.out:
        if args.out == args.model:
            print('refused: the output would overwrite the input; write beside it', file=sys.stderr)
            return 2
        with open(args.out, 'wb') as f:
            f.write(out)
        print('  wrote %s (%d bytes)' % (args.out, len(out)))
    else:
        print('  valid output (%d bytes); give an output file to write it' % len(out))
    return 0


if __name__ == '__main__':
    sys.exit(main())
