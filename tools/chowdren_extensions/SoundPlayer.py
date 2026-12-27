# Used SoundPlayer.mfx operations: 7 = stop by name, 13 = parameterized play.
# No legacy play_name stubs: policy/backend implementations are compiled sources.
from chowdren.writers.objects import ObjectWriter
from chowdren.writers.events import ActionMethodWriter,make_table
import json

class SoundPlayer(ObjectWriter):
    class_name='FrameObject'
    filename='esa/soundplayer_adapter'
    static=True

    def get_sources(self):
        return ['esa/soundplayer_adapter.cpp','esa/sound_player.cpp']

    def write_frame(self,writer):
        converter=self.converter
        if getattr(converter,'esa_sound_names_written',False):return
        converter.esa_sound_names_written=True
        names=sorted(converter.assets.sound_ids.items())
        for name,value in names:
            if any(ord(c)>127 or ord(c)<32 for c in name):
                raise NotImplementedError('Non-ASCII sound name needs the original runtime locale rules')
        header=converter.open_code('esa_sound_names.h')
        header.start_guard('ESA_SOUND_NAMES_H')
        header.putln('#include "assets.h"')
        header.putln('#include "esa/sound_player.h"')
        header.putln('static const esa::SoundName esa_sound_names[] = {')
        for name,value in names:header.putln('{%s, %s},'%(json.dumps(name),value))
        header.putln('};')
        header.putln('static const unsigned esa_sound_name_count = %d;'%len(names))
        header.close_guard('ESA_SOUND_NAMES_H')
        header.close()

class GlobalAction(ActionMethodWriter):
    has_object=False

actions=make_table(GlobalAction,{7:'esa::soundplayer_stop',13:'esa::soundplayer_play'})
conditions={}
expressions={}
def get_object():return SoundPlayer
