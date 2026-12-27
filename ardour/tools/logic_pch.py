# OpenLogic: one precompiled header for each big target.
#
# On Windows each file opened more than 2000 headers in some 100 folders, and
# that was nine tenths of the time (17 s of 19). To use it:
#   obj.features = Utils.to_list (obj.features) + ['pch']; obj.pch = 'some.h'
# Files in obj.no_pch are compiled as always.

from waflib import Task
from waflib.TaskGen import feature, after_method

class gchx(Task.classes['cxx'] if 'cxx' in Task.classes else Task.Task):
    run_str = '${CXX} ${CXXFLAGS} ${CPPPATH_ST:INCPATHS} ${DEFINES_ST:DEFINES} ${CPPFLAGS} -x c++-header ${SRC} -o ${TGT}'
    color = 'BLUE'
    ext_out = ['.h']

    def keyword(self):
        return 'Precompiling'

def without_ccache(env):
    # it would read the whole header each time; the header is faster by itself
    env.CXX = [c for c in env.CXX if 'ccache' not in c]

@feature('pch')
@after_method('process_source', 'apply_incpaths', 'propagate_uselib_vars', 'process_use', 'apply_link')
def use_pch(self):
    header = self.path.find_resource(self.pch)
    skip = getattr(self, 'no_pch', [])
    tasks = [t for t in self.compiled_tasks if t.__class__.__name__ == 'cxx' and t.inputs[0].name not in skip]
    if not tasks:
        return
    out = header.change_ext('.h.gch', '.h')
    gch = self.create_task('gchx', header, out)
    gch.env = self.env.derive()
    without_ccache(gch.env)
    use = out.abspath().replace('\\', '/')[:-len('.gch')]
    env = self.env.derive()
    without_ccache(env)
    env.append_value('CXXFLAGS', ['-Winvalid-pch', '-include', use])
    for t in tasks:
        t.env = env
        t.dep_nodes.append(out)
        t.set_run_after(gch)
