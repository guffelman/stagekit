import atexit, os, time, bpy

EDITS = ('is_updated_geometry', 'is_updated_transform', 'is_updated_shading')
QUIET = 0.15
state = {'changed': 0.0, 'writing': False, 'cost': 0.0}
source = bpy.data.filepath
folder, name = os.path.split(source)
copy = os.path.join(folder, '.' + name[:-len('.blend')] + '.live.blend')
draft = copy + '.new'

def forget():
    if os.path.exists(copy):
        os.remove(copy)

def write():
    if not state['changed'] or bpy.data.filepath != source:
        return QUIET
    if time.monotonic() - state['changed'] < max(QUIET, state['cost'] * 5):
        return QUIET
    state['changed'], state['writing'] = 0.0, True
    start = time.monotonic()
    state['problems'] = find_problems()
    try:
        bpy.ops.wm.save_as_mainfile(filepath=draft, copy=True, check_existing=False)
        os.replace(draft, copy)
    finally:
        state['cost'], state['writing'] = time.monotonic() - start, False
    return QUIET

@bpy.app.handlers.persistent
def edited(scene, graph):
    screen = bpy.context.screen
    if state['writing'] or (screen and screen.is_animation_playing):
        return
    if any(getattr(update, edit) for update in graph.updates for edit in EDITS):
        state['changed'] = time.monotonic()

@bpy.app.handlers.persistent
def saved(path):
    if not state['writing']:
        state['changed'] = 0.0
        forget()

forget()
atexit.register(forget)
bpy.app.handlers.depsgraph_update_post.append(edited)
bpy.app.handlers.save_post.append(saved)
bpy.app.timers.register(write, persistent=True)
