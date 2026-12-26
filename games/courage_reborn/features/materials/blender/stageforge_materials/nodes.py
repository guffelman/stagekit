import bpy

from .patterns import pattern

LIGHT = (-0.35, -0.55, 0.76)
KINDS = ("color", "shine", "alpha")


def color(red, green, blue):
    return (*((value / 255) ** 2.2 for value in (red, green, blue)), 1)


class Nodes:
    def __init__(self, name):
        self.material = bpy.data.materials.new(name)
        self.material.use_nodes = True
        self.tree = self.material.node_tree
        self.tree.nodes.clear()

    def node(self, kind, **settings):
        node = self.tree.nodes.new(kind)
        inputs = settings.pop("inputs", {})
        for key, value in settings.items():
            setattr(node, key, value)
        for key, value in inputs.items():
            self.put(node.inputs[key], value)
        return node

    def put(self, socket, value):
        if hasattr(value, "links"):
            self.tree.links.new(value, socket)
        else:
            socket.default_value = value

    def math(self, kind, a, b=0.0, clamp=False):
        return self.node("ShaderNodeMath", operation=kind, use_clamp=clamp, inputs={0: a, 1: b}).outputs[0]

    def between(self, value, low, high, start=0.0, end=1.0):
        return self.node("ShaderNodeMapRange", interpolation_type="SMOOTHSTEP", inputs={"Value": value, "From Min": low, "From Max": high, "To Min": start, "To Max": end}).outputs[0]

    def mix(self, share, a, b, kind="MIX"):
        node = self.node("ShaderNodeMix", data_type="RGBA", blend_type=kind)
        self.put(node.inputs["Factor"], share)
        self.put(node.inputs[6], a)
        self.put(node.inputs[7], b)
        return node.outputs[2]

    def gray(self, value):
        return self.node("ShaderNodeCombineColor", inputs={0: value, 1: value, 2: value}).outputs[0]

    def place(self, scale=None):
        place = self.node("ShaderNodeTexCoord").outputs["Object"]
        if scale is None:
            return place
        return self.node("ShaderNodeMapping", inputs={"Vector": place, "Scale": scale}).outputs[0]

    def mark(self, name):
        return self.node("ShaderNodeAttribute", attribute_name=name).outputs["Fac"]

    def band(self, value, low, high, soft=0.002):
        return self.math("MULTIPLY", self.between(value, low - soft, low + soft), self.between(value, high - soft, high + soft, 1.0, 0.0))

    def noise(self, scale, detail=4, rough=0.6, stretch=None):
        return self.node("ShaderNodeTexNoise", inputs={"Vector": self.place(stretch), "Scale": scale, "Detail": detail, "Roughness": rough}).outputs[0]

    def cells(self, scale, feature="DISTANCE_TO_EDGE"):
        return self.node("ShaderNodeTexVoronoi", feature=feature, inputs={"Vector": self.place(), "Scale": scale}).outputs["Distance"]

    def pattern(self, name, repeats):
        return self.node("ShaderNodeTexImage", image=pattern(name), projection="BOX", projection_blend=0.25, inputs={"Vector": self.place((repeats,) * 3)}).outputs["Color"]

    def outputs(self, **sockets):
        self.node("ShaderNodeOutputMaterial", name="out")
        for kind in KINDS:
            self.node("ShaderNodeEmission", name=kind, inputs={"Color": sockets.get(kind, (1, 1, 1, 1) if kind == "alpha" else (0, 0, 0, 1))})
        show(self.material, "color")
        return self.material

    def lit(self, base, height=None, bump=0.4, closed=0.12, shine=0.0, edge=0.5, edge_color=(1, 1, 1, 1), least=0.34, dirt=0.55, alone=False, metal=None, alpha=None):
        normal = self.node("ShaderNodeNewGeometry")
        facing = normal.outputs["Normal"]
        if height is not None:
            facing = self.node("ShaderNodeBump", inputs={"Strength": bump, "Distance": 0.02, "Height": height}).outputs[0]
        toward = self.node("ShaderNodeVectorMath", operation="DOT_PRODUCT", inputs={0: facing, 1: LIGHT}).outputs["Value"]
        light = self.between(toward, -0.75, 1.0, least, 1.18)
        shut = self.node("ShaderNodeAmbientOcclusion", samples=24, only_local=alone, inputs={"Distance": closed, "Normal": facing}).outputs["AO"]
        light = self.math("MULTIPLY", light, self.between(shut, 0.15, 0.95, 1 - dirt, 1.0))
        out = self.mix(1.0, base, self.gray(light), "MULTIPLY")
        worn = self.math("MULTIPLY", self.between(normal.outputs["Pointiness"], 0.515, 0.58), self.between(self.noise(9), 0.35, 0.6))
        out = self.mix(self.math("MULTIPLY", worn, edge), out, edge_color)
        if shine:
            out = self.mix(self.between(toward, 0.72, 1.0, 0.0, shine), out, (1, 1, 1, 1), "ADD")
        sockets = {"color": out}
        if metal is not None:
            polish = self.math("MULTIPLY", self.between(shut, 0.3, 0.95), self.between(toward, -0.9, 0.7, 0.45, 1.0))
            sockets["shine"] = self.mix(1.0, metal, self.gray(self.math("ADD", polish, self.math("MULTIPLY", worn, edge * 0.4))), "MULTIPLY")
        if alpha is not None:
            sockets["alpha"] = self.gray(alpha)
        return self.outputs(**sockets)


def show(material, kind):
    nodes = material.node_tree.nodes
    material.node_tree.links.new(nodes[kind].outputs[0], nodes["out"].inputs[0])
