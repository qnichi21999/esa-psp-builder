#!/usr/bin/env python2
"""Build the legacy MMF reader/recompiler with a local PyPy 2.7 toolchain.

Run from vendor/anaconda. This intentionally omits unrelated optional codecs.
"""
import os
from setuptools import setup, Extension
from Cython.Build import cythonize

names = [line.strip() for line in open('names.txt','rb').read().splitlines() if line.strip() and not line.startswith('#')]
extensions = [Extension(name, [name.replace('.', '/')+'.pyx'], language='c++',
                        include_dirs=['./mmfparser/player'],
                        define_macros=[('TRANS_START', '99')]) for name in names]
setup(name='esa-mmf-reader', ext_modules=cythonize(extensions,
      compile_time_env={'IS_PYPY':True, 'USE_TRANS':True},
      compiler_directives={'language_level':2, 'cdivision':True, 'wraparound':False}))
