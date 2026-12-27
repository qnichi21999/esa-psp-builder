"""Index the original Fusion room creation events by layer and object ID."""
import re
from collections import defaultdict

CELL='((ArrayObject*)get_instance(array_120_instances))->get_value(loop_loadx_index, loop_loady_index, loop_loadz_index)'
def room_loader(s,bodies):
    start=s.index('void Frames::loop_loady_2()')
    end=s.index('\n}',start)
    events=s[start:end].splitlines()[2:]
    expected=['    event_func_%d();'%i for i in range(313,713)]
    if events!=expected:raise ValueError('Unexpected room load event order')
    def require(test):
        if not test:raise ValueError('Unrecognized room load condition in this ESA export')
    cases=defaultdict(list)
    for i in range(313,713):
        body=bodies[str(i)]
        # The input array and loop cursor are read-only for a cell. In
        # particular, do not move the random draws in event 707.
        require(not re.search(r'array_120_instances\)\)->(?!get_value)|'
                              r'loop_load[xyz]_(index|running)\s*[-+*/]?=[^=]|'
                              r'add_object\(create_array_|\bloop_load[xyz]_2\(',body))
        require(body.count('// event ')==1)
        lines=[l.strip().split(' goto ')[0] for l in body.splitlines()[2:]]
        require(re.fullmatch(r'if \(!\(group_system_1(?: && group_\w+)?\)\)',lines[0]))
        if i<=706:
            require(lines[1]=='if (!((loop_loadz_index) == (4)))')
            if i==313:
                require(lines[2]==f'if (!(({CELL}) > (0)))')
            elif i==690:
                require(lines[2:4]==[f'if (!(({CELL}) >= (352)))',f'if (!(({CELL}) <= (355)))'])
                for k in range(352,356):cases[k].append(i)
            else:
                m=re.fullmatch(r'if \(!\(\('+re.escape(CELL)+r'\) == \((\d+)\)\)\)',lines[2])
                require(m)
                cases[int(m[1])].append(i)
        elif i>707:
            z=['< (2)','== (2)','== (3)','== (5)','== (6)'][i-708]
            require(lines[1]==f'if (!(({CELL}) > (0)))')
            require(lines[2]==f'if (!((loop_loadz_index) {z}))')
    code=['void Frames::loop_loady_2()','{',
          '    if (!group_system_1) return;',
          '    const int cell='+CELL+';',
          '    if (loop_loadz_index==4) {',
          '        if (cell>0) event_func_313();',
          '        switch (cell) {']
    for k,ids in sorted(cases.items()):
        code.append(f'        case {k}: '+''.join(f'event_func_{i}(); ' for i in ids)+'break;')
    code+=['        }','    }','    event_func_707();',
           '    if (cell<=0) return;',
           '    switch (loop_loadz_index) {',
           '    case 0: case 1: event_func_708(); break;',
           '    case 2: event_func_709(); break;',
           '    case 3: event_func_710(); break;',
           '    case 5: event_func_711(); break;',
           '    case 6: event_func_712(); break;',
           '    }']
    print('Room loader:',len(cases),'distinct object IDs, max',max(map(len,cases.values())),'specific handlers per cell',flush=True)
    return s[:start]+'\n'.join(code)+s[end:]
