import json, os, sys, time, traceback, bpy

folder = sys.argv[-1]
job, answer = os.path.join(folder, 'job.json'), os.path.join(folder, 'answer.txt')
parent, quiet_since = os.getppid(), time.monotonic()
IDLE_SECONDS = 300

def convert(source, target, script):
    if source.endswith('.blend'):
        bpy.ops.wm.open_mainfile(filepath=source, load_ui=False, use_scripts=False)
        for thing in [thing for thing in bpy.data.objects if 'stageforge_around' in thing]:
            bpy.data.objects.remove(thing)
    else:
        bpy.ops.wm.read_factory_settings()
    sys.argv = ['blender', '--', source, target]
    exec(script, {'__name__': '__main__'})

while os.getppid() == parent and time.monotonic() - quiet_since < IDLE_SECONDS:
    if not os.path.exists(job):
        time.sleep(0.005)
        continue
    with open(job, encoding='utf-8') as file:
        work = json.load(file)
    os.remove(job)
    problem = ''
    try:
        convert(work['source'], work['target'], work['script'])
    except Exception:
        problem = traceback.format_exc()
    with open(answer + '.new', 'w', encoding='utf-8') as file:
        file.write(problem)
    os.replace(answer + '.new', answer)
    quiet_since = time.monotonic()
