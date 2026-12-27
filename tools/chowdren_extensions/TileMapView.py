from chowdren.writers.objects import ObjectWriter
from chowdren.writers.events import (ActionMethodWriter,ConditionMethodWriter,
    ExpressionMethodWriter,ConditionWriter,TrueCondition,make_table)

class TileMapView(ObjectWriter):
    class_name='TileMapViewObject'
    filename='esa/tilemap_view_adapter'
    use_alterables=True
    update=True

    def initialize(self):
        self.add_event_callback('call_tile')
        self.add_event_callback('call_layer')

    def has_sleep(self):return False

    def get_sources(self):
        return ['esa/tilemap_view_adapter.cpp','esa/tilemap_view.cpp']

    def write_init(self,writer):
        data=self.get_data()
        width=data.readShort();height=data.readShort()
        auto_scroll=data.readByte()!=0;transparent=data.readByte()!=0
        data.skipBytes(2)
        unused=data.readInt();background=data.readInt(True)
        min_layer=data.readShort();max_layer=data.readShort()
        flags=data.readByte(True)
        writer.putlnc('width = %s;',width);writer.putlnc('height = %s;',height)
        writer.putlnc('auto_scroll = %s;',int(auto_scroll))
        writer.putlnc('transparent = %s;',int(transparent))
        writer.putlnc('background = %s;',background)
        writer.putlnc('view.min_layer = %s;',min_layer)
        writer.putlnc('view.max_layer = %s;',max_layer)
        writer.putlnc('view.outside_collision = %s;',int(bool(flags&1)))
        writer.putlnc('view.fine_collision = %s;',int(bool(flags&2)))
        writer.putlnc('view.accurate_clip = %s;',int(bool(flags&4)))

    def write_frame(self,writer):
        self.write_event_callback('call_tile',writer,self.get_object_conditions(1))
        self.write_event_callback('call_layer',writer,self.get_object_conditions(3,4))

class Overlaps(ConditionWriter):
    custom=True
    has_object=False
    is_always=True

    def write(self,writer):
        converter=self.converter
        p=self.parameters[0].loader
        target=(p.objectInfo,p.objectType)
        viewport=converter.get_object((self.data.objectInfo,self.data.objectType))
        selected=converter.create_list(target,writer)
        layer=self.convert_index(1)
        writer.putlnc('if (!%s->collision_ready(%s)) %s',viewport,layer,converter.event_break)
        writer.putlnc('for (%s esa_tile_it(%s); !esa_tile_it.end(); ++esa_tile_it) {',
            converter.get_iter_type(target),selected)
        writer.indent()
        converter.set_iterator(target,selected,'*esa_tile_it')
        target_object=converter.get_object(target)
        test='%s->overlaps_object(%s, %s)'%(viewport,target_object,self.convert_index(1))
        if not self.data.otherFlags['Not']:test='!('+test+')'
        writer.putlnc('if (%s) esa_tile_it.deselect();',test)
        writer.end_brace()
        converter.set_iterator(None)
        writer.putlnc('if (!%s.has_selection()) %s',selected,converter.event_break)

actions=make_table(ActionMethodWriter,{
    3:'tile_offset',4:'.view.tile_callbacks = true',6:'tile_value',12:'tile_tint',
    18:'.view.layer_callbacks = true'
})
conditions=make_table(ConditionMethodWriter,{0:Overlaps,1:TrueCondition,2:'point_solid'})
expressions=make_table(ExpressionMethodWriter,{
    2:'.view.callback_x',3:'.view.callback_y',11:'.view.callback_layer'
})

def get_object():return TileMapView
