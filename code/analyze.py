#!/usr/bin/env python3
"""Summarizes results/*.csv into the tables and plot data of the paper.

Usage: python3 analyze.py [results_dir] [output_dir]
Writes whitespace separated .dat files (for pgfplots) and .tex table
fragments to output_dir (default ../overleaf/data).
"""
import os
import sys
import pandas as pd
import numpy as np

RES = sys.argv[1] if len(sys.argv) > 1 else 'results'
OUT = sys.argv[2] if len(sys.argv) > 2 else '../overleaf/data'
os.makedirs(OUT, exist_ok=True)

KEYSIZE = {'fraction': 8, 'u32': 4, 'u64': 8}
NAMES = {'IT': 'IT', '0BST': '0BST', 'H0BST': 'H0BST', 'Splay': 'Splay',
         'RB': 'RB', 'std::set': 'stdset', 'tlx::btree': 'tlx',
         'Sorted': 'Sorted'}
TEXNAMES = {'IT': r'\IT', '0BST': r'\OBST', 'H0BST': r'\HOBST',
            'Splay': 'Splay', 'RB': 'RB (C)', 'std::set': r'\texttt{std::set}',
            'tlx::btree': r'\texttt{tlx::btree}', 'Sorted': 'Sorted array'}
ORDER = ['IT', '0BST', 'H0BST', 'tlx::btree', 'std::set', 'RB', 'Splay',
         'Sorted']


def load(name):
    f = os.path.join(RES, name)
    if not os.path.exists(f):
        return None
    d = pd.read_csv(f)
    d['params'] = d['params'].fillna('')
    d['ks'] = d['key'].map(KEYSIZE)
    # Number of elements at the end of each phase (the benchmark reports
    # the size before the phase updates it)
    d['size'] = np.select([d.phase == 'delete', d.phase == 'drain'],
                          [d['n'] - d['n'] // 2, 0], d['n'])
    d['payload'] = d['size'] * d['ks']
    d['held'] = d['heap'] + d['pool']
    # bits of overhead per element, steady state and peak
    sz = d['size'].where(d['size'] > 0, np.nan)
    d['ovh_bits'] = (d['held'] - d['payload']) * 8 / sz
    d['peak_bits'] = (d['peak'] + d['pool'] - d['payload']) * 8 / sz
    d['struct_bits'] = (d['key_bytes'] + d['ovh_bytes'] - d['payload']) * 8 / sz
    d['alloc_bits'] = (d['held'] - d['key_bytes'] - d['ovh_bytes']) * 8 / sz
    d['free_bits'] = d['free'].where(d['free'] >= 0, np.nan) * 8 / sz
    d['fp_bits'] = (d['footprint'] + d['pool'] - d['payload']) * 8 / sz
    d['bytes_per_elem'] = d['held'] / sz
    return d


def med(d, keys, cols):
    return d.groupby(keys)[cols].median().reset_index()


def write_dat(df, fname):
    df.to_csv(os.path.join(OUT, fname), sep=' ', index=False,
              float_format='%.4g', na_rep='nan')


def fmt(x, nd=0):
    if pd.isna(x):
        return '--'
    return f'{x:,.{nd}f}'.replace(',', '{,}')


# ---------------------------------------------------------------- scaling
d = load('scaling.csv')
if d is not None:
    d['lgn'] = np.log2(d['n']).round().astype(int)
    pow2 = (d['n'] & (d['n'] - 1)) == 0
    ours = d['struct'].isin(['0BST', 'H0BST'])
    # Best case of the 0BST (n a power of two, a single array) kept apart
    best = d[ours & pow2].copy()
    if len(best):
        mb = med(best, ['struct', 'lgn', 'phase'], ['ns_per_op'])
        for s in mb['struct'].unique():
            for ph in mb['phase'].unique():
                x = mb[(mb.struct == s) & (mb.phase == ph)].sort_values('lgn')
                write_dat(x[['lgn', 'ns_per_op']],
                          f'scalingp2-{NAMES[s]}-{ph.replace("+", "p").replace("-", "m")}.dat')
    if (ours & ~pow2).any():
        d = d[~(ours & pow2)]
    m = med(d, ['struct', 'lgn', 'phase'],
            ['ns_per_op', 'ovh_bits', 'peak_bits', 'fp_bits', 'free_bits'])
    for s in m['struct'].unique():
        for ph in m['phase'].unique():
            x = m[(m.struct == s) & (m.phase == ph)].sort_values('lgn')
            if len(x):
                write_dat(x[['lgn', 'ns_per_op', 'ovh_bits', 'peak_bits',
                             'fp_bits', 'free_bits']],
                          f'scaling-{NAMES[s]}-{ph.replace("+", "p").replace("-", "m")}.dat')
    # Table: time per operation at the largest n
    big = m['lgn'].max()
    rows = []
    for s in ORDER:
        x = m[(m.struct == s) & (m.lgn == big)].set_index('phase')
        if len(x) == 0:
            continue
        rows.append((s, x))
    with open(os.path.join(OUT, 'time-table.tex'), 'w') as f:
        for s, x in rows:
            f.write(TEXNAMES[s])
            for ph in ['insert', 'find+', 'find-', 'churn', 'delete', 'drain']:
                f.write(' & ' + fmt(x.loc[ph, 'ns_per_op']) if ph in x.index else ' & --')
            f.write(r' \\' + '\n')
    # Table: space after the insertions, for each n
    sp = m[m.phase == 'insert']
    with open(os.path.join(OUT, 'space-table.tex'), 'w') as f:
        for s in ORDER:
            x = sp[sp.struct == s].set_index('lgn')
            if len(x) == 0:
                continue
            f.write(TEXNAMES[s])
            for lg in sorted(sp.lgn.unique()):
                f.write(' & ' + (fmt(x.loc[lg, 'ovh_bits'], 1) if lg in x.index else '--'))
            f.write(r' \\' + '\n')
    print('scaling: max lg n =', big)

# Space breakdown at a fixed n, after each phase
if d is not None:
    lg = 22 if 22 in d['lgn'].values else d['lgn'].max()
    x = d[d.lgn == lg]
    b = med(x, ['struct', 'phase'],
            ['ovh_bits', 'struct_bits', 'alloc_bits', 'free_bits', 'peak_bits',
             'fp_bits', 'bytes_per_elem', 'hwm_kb', 'chunks'])
    with open(os.path.join(OUT, 'breakdown-table.tex'), 'w') as f:
        for s in ORDER:
            y = b[b.struct == s].set_index('phase')
            if len(y) == 0:
                continue
            f.write(TEXNAMES[s])
            for ph in ['insert', 'churn', 'delete']:
                r = y.loc[ph]
                f.write(' & ' + fmt(r.struct_bits, 1) + ' & ' + fmt(r.alloc_bits, 1)
                        + ' & ' + fmt(r.free_bits, 1))
            f.write(' & ' + fmt(y.loc['insert', 'peak_bits'], 0))
            f.write(r' \\' + '\n')
    write_dat(b, f'breakdown-{lg}.dat')

# ------------------------------------------------------------------- keys
k = load('keys.csv')
if k is not None:
    m = med(k, ['struct', 'key', 'phase'], ['ns_per_op', 'ovh_bits'])
    with open(os.path.join(OUT, 'keys-table.tex'), 'w') as f:
        for s in ORDER:
            y = m[m.struct == s]
            if len(y) == 0:
                continue
            f.write(TEXNAMES[s])
            for key in ['u32', 'u64', 'fraction']:
                z = y[y.key == key].set_index('phase')
                for ph in ['insert', 'find+']:
                    f.write(' & ' + (fmt(z.loc[ph, 'ns_per_op']) if ph in z.index else '--'))
                f.write(' & ' + (fmt(z.loc['insert', 'ovh_bits'], 1) if 'insert' in z.index else '--'))
            f.write(r' \\' + '\n')

# ----------------------------------------------------------------- tsweep
t = load('tsweep.csv')
if t is not None:
    t['t'] = t['params'].str.extract(r't=(\d+)').astype(float)
    t['alpha'] = t['params'].str.extract(r'alpha=([\d.]+)').astype(float)
    t['cal'] = t['alpha'] == 0
    m = med(t, ['cal', 't', 'phase'], ['ns_per_op', 'ovh_bits', 'peak_bits'])
    for cal in [True, False]:
        y = m[m.cal == cal]
        piv = y.pivot(index='t', columns='phase', values='ns_per_op')
        piv.columns = [c.replace('+', 'p').replace('-', 'm') for c in piv.columns]
        piv['bits'] = y[y.phase == 'insert'].set_index('t')['ovh_bits']
        piv['churnbits'] = y[y.phase == 'churn'].set_index('t')['ovh_bits']
        piv = piv.reset_index()
        write_dat(piv, 'tsweep-%s.dat' % ('cal' if cal else 'q'))

# ----------------------------------------------------------------- rsweep
r = load('rsweep.csv')
if r is not None:
    r['r'] = r['params'].str.extract(r'r=([\d.]+)').astype(float)
    m = med(r, ['struct', 'r', 'phase'], ['ns_per_op', 'ovh_bits', 'peak_bits', 'fp_bits'])
    for s in m['struct'].unique():
        y = m[m.struct == s]
        piv = y.pivot(index='r', columns='phase', values='ns_per_op')
        piv.columns = [c.replace('+', 'p').replace('-', 'm') for c in piv.columns]
        piv['churnbits'] = y[y.phase == 'churn'].set_index('r')['ovh_bits']
        piv['deletebits'] = y[y.phase == 'delete'].set_index('r')['ovh_bits']
        piv = piv.reset_index()
        write_dat(piv, f'rsweep-{NAMES[s]}.dat')

# ----------------------------------------------------------------- csweep
c = load('csweep.csv')
if c is not None:
    c['c'] = c['params'].str.extract(r'c=([\d.]+)').astype(float)
    m = med(c, ['c', 'phase'], ['ns_per_op', 'ovh_bits', 'peak_bits'])
    piv = m.pivot(index='c', columns='phase', values='ns_per_op')
    piv.columns = [x.replace('+', 'p').replace('-', 'm') for x in piv.columns]
    piv['bits'] = m[m.phase == 'insert'].set_index('c')['ovh_bits']
    piv = piv.reset_index()
    write_dat(piv, 'csweep.dat')

# ------------------------------------------------------------------ width
w = load('width.csv')
if w is not None:
    w['cfg'] = w['bits'].astype(str) + w['libc'].map({'glibc': 'g', 'other': 'm'})
    w['rss_bpe'] = w['rss_kb'] * 1024 / w['size'].where(w['size'] > 0)
    m = med(w, ['struct', 'key', 'cfg', 'phase'],
            ['ns_per_op', 'ovh_bits', 'rss_bpe', 'bytes_per_elem'])
    with open(os.path.join(OUT, 'width-table.tex'), 'w') as f:
        for key in ['u32', 'fraction']:
            for s in ORDER:
                y = m[(m.struct == s) & (m.key == key)]
                if len(y) == 0:
                    continue
                f.write(TEXNAMES[s] + ' & ' + (r'\texttt{u32}' if key == 'u32' else 'fraction'))
                for cfg in ['32m', '64m', '64g']:
                    z = y[y.cfg == cfg].set_index('phase')
                    if 'insert' in z.index:
                        f.write(' & ' + fmt(z.loc['insert', 'rss_bpe'], 1)
                                + ' & ' + fmt(z.loc['find+', 'ns_per_op']))
                    else:
                        f.write(' & -- & --')
                f.write(r' \\' + '\n')

# ------------------------------------------------------------------ cache
cc = None
f = os.path.join(RES, 'cache.csv')
if os.path.exists(f):
    cc = pd.read_csv(f)
    ops = cc['ops']
    cc['ir'] = cc['cg_ir'] / ops
    cc['d1'] = cc['cg_d1'] / ops
    cc['ll'] = cc['cg_ll'] / ops
    with open(os.path.join(OUT, 'cache-table.tex'), 'w') as g:
        for s in ORDER:
            y = cc[cc.struct == s].set_index('phase')
            if len(y) == 0:
                continue
            g.write(TEXNAMES[s])
            for ph in ['insert', 'find+', 'churn']:
                if ph in y.index:
                    g.write(' & ' + fmt(y.loc[ph, 'ir']) + ' & ' + fmt(y.loc[ph, 'd1'], 1)
                            + ' & ' + fmt(y.loc[ph, 'll'], 1))
                else:
                    g.write(' & -- & -- & --')
            g.write(r' \\' + '\n')

print('written to', OUT)
