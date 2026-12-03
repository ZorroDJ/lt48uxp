#!/usr/bin/env python3
"""Regression: ignored core.c must fail packaging despite working-tree presence."""
import importlib.util,subprocess,tempfile
from pathlib import Path
p=Path(__file__).with_name('check-source.py');spec=importlib.util.spec_from_file_location('source_check',p);mod=importlib.util.module_from_spec(spec);spec.loader.exec_module(mod)
with tempfile.TemporaryDirectory(prefix='lt48-source-check-') as t:
 root=Path(t)
 files=['LICENSE','CMakeLists.txt','core_sources.cmake','c/apps/cli/main.c','c/apps/gtk/main.c','c/apps/gtk/property_sheet.c']
 for f in files:q=root/f;q.parent.mkdir(parents=True,exist_ok=True);q.write_text('')
 (root/'core_sources.cmake').write_text('add_library(core\n c/src/core.c\n)\n')
 def rejected(fragment):
  try:mod.check(root)
  except RuntimeError as e:assert fragment in str(e),str(e)
  else:raise AssertionError('incomplete source accepted')
 rejected('missing source: c/src/core.c')
 core=root/'c/src/core.c';core.parent.mkdir(parents=True,exist_ok=True);core.write_text('/* authored core */\n')
 subprocess.run(['git','init','-q',str(root)],check=True)
 (root/'.gitignore').write_text('core.*\n')
 subprocess.run(['git','-C',str(root),'add','.'],check=True)
 rejected('not tracked for source publication: c/src/core.c')
 subprocess.run(['git','-C',str(root),'add','-f','c/src/core.c'],check=True)
 assert mod.check(root)==7
 tree=subprocess.check_output(['git','-C',str(root),'write-tree'],text=True).strip()
 import tarfile,io
 archive=subprocess.check_output(['git','-C',str(root),'archive',tree])
 with tarfile.open(fileobj=io.BytesIO(archive)) as tf:assert 'c/src/core.c' in tf.getnames()
 print('PASS missing/ignored core.c rejected; tracked core.c accepted and present in Git source archive')
