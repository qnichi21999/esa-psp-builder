# Legacy joystick.mfx support. See engine/legacy_joystick.cpp.
from chowdren.writers.objects import ObjectWriter
from chowdren.writers.events import ActionMethodWriter, ConditionMethodWriter, ExpressionMethodWriter, make_table

class Joystick(ObjectWriter):
    class_name='LegacyJoystickObject'
    filename='esa/joystick_adapter'
    use_alterables=True
    update=True
    disable_kill=True

    def has_sleep(self):return False

    def get_sources(self):
        return ['esa/joystick_adapter.cpp','esa/legacy_joystick.cpp',
                'esa/psp_options.cpp','esa/psp_session.cpp']

actions=make_table(ActionMethodWriter,{0:'ignore',1:'restore'})
conditions=make_table(ConditionMethodWriter,{
    0:'pressed',2:'attached',4:'pressed_once',5:'pressed_once',7:'any_pressed_once'
})
expressions=make_table(ExpressionMethodWriter,{
    0:'axis_x',1:'axis_y',6:'pov_degrees',22:'last_press',24:'attached_count()'
})

def get_object():return Joystick
