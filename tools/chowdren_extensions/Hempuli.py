# See engine/byte_strings.h for the Hempuli expression adapters.
from chowdren.writers.objects import ObjectWriter
from chowdren.writers.events import ExpressionMethodWriter, make_table

class Hempuli(ObjectWriter):
    class_name='FrameObject'
    filename='esa/byte_strings'

    def get_sources(self):
        return []

class ByteAt(ExpressionMethodWriter):
    has_object=False
    method='esa::byte_at'

class ReplaceByte(ExpressionMethodWriter):
    has_object=False
    method='esa::replace_byte'

actions={}
conditions={}
expressions=make_table(ExpressionMethodWriter,{0:ByteAt,1:ReplaceByte})

def get_object():return Hempuli
