# The implemented data operations follow clickteam-plugin/TileMap, Main.cpp.
from chowdren.writers.objects import ObjectWriter
from chowdren.writers.events import ActionMethodWriter, ExpressionMethodWriter, make_table

class TileMap(ObjectWriter):
    class_name='TileMapObject'
    filename='esa/tilemap_adapter'
    use_alterables=True

    def get_sources(self):
        return ['esa/tilemap_adapter.cpp','esa/tilemap.cpp']

    def write_init(self,writer):
        data=self.get_data()
        width=data.readShort(True)
        height=data.readByte(True)
        path_mode=data.readByte(True)
        images=[data.readShort(True) for _ in xrange(16)]
        count=data.readByte(True)&31
        if count:
            raise NotImplementedError('TileMap edit-time tilesets need an image resource adapter')
        writer.putlnc('map.tile_width = %s;',width)
        writer.putlnc('map.tile_height = %s;',height)

class AddSurfaceTilesets(ActionMethodWriter):
    def write(self,writer):
        source=self.parameters[0].loader
        obj=self.converter.get_object((source.objectInfo,source.objectType))
        writer.put('add_surface_tilesets(%s);'%obj)

class AttachViewport(ActionMethodWriter):
    def write(self,writer):
        source=self.parameters[0].loader
        obj=self.converter.get_object((source.objectInfo,source.objectType))
        writer.put('attach_viewport(%s);'%obj)

actions=make_table(ActionMethodWriter,{
    7:'set_tile',8:'select_layer',11:AttachViewport,23:'clear_tile',24:'fill_area',25:AddSurfaceTilesets,
    29:'add_layer',43:'clear_tilesets',45:'clear_layer',59:'set_sublayer_value',60:'add_medium_sublayer'
})
conditions={}
expressions=make_table(ExpressionMethodWriter,{
    0:'tileset_width',1:'tileset_height',2:'layer_width',12:'layer_tileset_x',
    15:'layer_count()',24:'sublayer_int'
})

def get_object():return TileMap
