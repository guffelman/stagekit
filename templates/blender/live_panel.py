import json

KINDS = json.loads(@kinds@)
AROUND = 'stageforge_around'
around_file = os.path.join(folder, '.' + name[:-len('.blend')] + '.around.blend')
LARGEST_PICTURE, MOST_TRIANGLES, MOST_WEIGHTS = 1024, 20000, 4

def problems_of(thing):
    mesh = thing.data
    triangles = sum(polygon.loop_total - 2 for polygon in mesh.polygons)
    if not any(slot.material for slot in thing.material_slots):
        yield 'has no material and will be white'
    elif not mesh.uv_layers and any(pictures_of(slot.material) for slot in thing.material_slots):
        yield 'has a picture but no UV map'
    if triangles > MOST_TRIANGLES:
        yield f'has {triangles:,} triangles, more than a room'
    if thing.find_armature() and any(len(vertex.groups) > MOST_WEIGHTS for vertex in mesh.vertices):
        yield 'has points on more than 4 bones'

def pictures_of(material):
    if material is None or material.node_tree is None:
        return []
    return [node.image for node in material.node_tree.nodes if node.type == 'TEX_IMAGE' and node.image]

def find_problems():
    found = []
    for thing in bpy.context.scene.objects:
        if thing.type == 'MESH' and AROUND not in thing:
            found += [(thing.name, text) for text in problems_of(thing)]
    used = {slot.material for thing in bpy.context.scene.objects for slot in thing.material_slots}
    for image in {image for material in used for image in pictures_of(material)}:
        width, height = image.size
        if not width:
            found.append((image.name, 'is a picture that cannot be found'))
        elif max(width, height) > LARGEST_PICTURE:
            found.append((image.name, f'is {width} x {height}, best is {LARGEST_PICTURE} or less'))
    return found

def named(key, kinds, plain):
    names = [plain] + sorted((name for name in kinds if name != plain), key=lambda name: kinds[name])
    def read(owner):
        value = owner.get(key, plain)
        return names.index(value) if value in names else 0
    def write(owner, index):
        owner[key] = names[index]
        state['changed'] = time.monotonic()
    items = [(name or 'plain', kinds[name], '') for name in names]
    return bpy.props.EnumProperty(items=items, get=read, set=write)

def switch(key):
    def write(owner, value):
        owner[key] = value
        state['changed'] = time.monotonic()
    return bpy.props.BoolProperty(get=lambda owner: bool(owner.get(key, True)), set=write)

def around():
    return next((thing for thing in bpy.data.objects if AROUND in thing), None)

def show_around():
    if around() or not os.path.exists(around_file):
        return
    with bpy.data.libraries.load(around_file, link=True, relative=True) as (source, target):
        target.collections = source.collections[:1]
    thing = bpy.data.objects.new('The room around it', None)
    thing.instance_type, thing.instance_collection = 'COLLECTION', target.collections[0]
    thing[AROUND] = thing.hide_select = True
    bpy.context.scene.collection.objects.link(thing)

class STAGEFORGE_OT_around(bpy.types.Operator):
    bl_idname, bl_label = 'stageforge.around', 'Show the room around it'

    @classmethod
    def poll(cls, context):
        return around() is not None or os.path.exists(around_file)

    def execute(self, context):
        thing = around()
        if thing:
            thing.hide_viewport = not thing.hide_viewport
        else:
            show_around()
        return {'FINISHED'}

class STAGEFORGE_PT_live(bpy.types.Panel):
    bl_label, bl_category = 'Stageforge', 'Stageforge'
    bl_space_type, bl_region_type = 'VIEW_3D', 'UI'

    def draw(self, context):
        layout, thing = self.layout, context.object
        linked = bpy.data.filepath == source
        layout.label(text='Changes show in the editor' if linked else 'Not linked to the editor',
                     icon='LINKED' if linked else 'UNLINKED')
        room = around()
        shown = room is not None and not room.hide_viewport
        layout.operator('stageforge.around', text='Hide the room around it' if shown else 'Show the room around it')
        if thing and thing.type == 'MESH':
            column = layout.column(heading='This object')
            column.prop(thing, 'stageforge_draw', text='Is drawn')
            column.prop(thing, 'stageforge_solid', text='Is solid')
        if thing and thing.active_material:
            column = layout.column()
            column.label(text='Material ' + thing.active_material.name)
            column.prop(thing.active_material, 'stageforge_surface', text='Surface')
            column.prop(thing.active_material, 'stageforge_steps', text='Steps')
        for owner, problem in state.get('problems', []):
            column = layout.column(align=True)
            column.label(text=owner, icon='ERROR')
            column.label(text=problem, icon='BLANK1')

def open_panel():
    for area in (area for window in bpy.context.window_manager.windows for area in window.screen.areas):
        if area.type == 'VIEW_3D':
            area.spaces.active.show_region_ui = True
            area.tag_redraw()
    bpy.app.timers.register(choose_panel, first_interval=0.3)

def choose_panel():
    for area in (area for window in bpy.context.window_manager.windows for area in window.screen.areas):
        for region in area.regions:
            if area.type == 'VIEW_3D' and region.type == 'UI':
                region.active_panel_category = 'Stageforge'
                region.tag_redraw()

bpy.types.Object.stageforge_draw = switch('draw')
bpy.types.Object.stageforge_solid = switch('solid')
bpy.types.Material.stageforge_surface = named('surface', KINDS['surfaces'], 'default')
bpy.types.Material.stageforge_steps = named('steps', {'': 'Plain', **KINDS['steps']}, '')
bpy.utils.register_class(STAGEFORGE_OT_around)
bpy.utils.register_class(STAGEFORGE_PT_live)
show_around()
state['problems'] = find_problems()
if not bpy.app.background:
    bpy.app.timers.register(open_panel, first_interval=0.3)
