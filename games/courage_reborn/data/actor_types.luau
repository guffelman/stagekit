declare class J3DLightInfo
	mLightPosition: Vec
	mLightDirection: Vec
	mColor: _GXColor
	mCosAtten: Vec
	mDistAtten: Vec
end
declare class J3DLightObj
	mInfo: J3DLightInfo
	mLightObj: _GXLightObj
end
declare class Vec
	x: number
	y: number
	z: number
end
declare class _GXColor
	r: number
	g: number
	b: number
	a: number
end
declare class _GXColorS10
	r: number
	g: number
	b: number
	a: number
end
declare class _GXLightObj
	dummy: any
end
declare class actor_attention_types
	distances: any
	field_0xa: number
	position: cXyz
	flags: number
end
declare class actor_place
	pos: cXyz
	angle: csXyz
	roomNo: number
	field_0x13: number
end
declare class cXyz
	x: number
	y: number
	z: number
end
declare class create_tag_class
	mpNode: node_class
	mpTagData: any
	mbIsUse: number
end
declare class csXyz
	x: number
	y: number
	z: number
end
declare class dEvt_info_c
	mCommand: number
	mCondition: number
	mEventId: number
	mMapToolId: number
	mIndex: number
	mArchiveName: any
	field_0x10: number
	field_0x14: any
end
declare class dKy_tevstr_c
	mLightObj: J3DLightObj
	mLights: any
	field_0x32c: cXyz
	mLightPosWorld: cXyz
	field_0x344: number
	AmbCol: _GXColorS10
	FogCol: _GXColorS10
	TevColor: _GXColorS10
	TevKColor: _GXColor
	mLightInf: _GXColor
	mFogStartZ: number
	mFogEndZ: number
	pat_ratio: number
	field_0x374: number
	Material_id: number
	Type: number
	mInitTimer: number
	UseCol: number
	PrevCol: number
	wether_pat1: number
	wether_pat0: number
	room_no: number
	YukaCol: number
	mLightMode: number
	Material_use_fg: number
	field_0x384: number
	field_0x385: number
end
declare class delete_tag_class
	base: create_tag_class
	layer: any
	timer: number
end
declare class draw_priority_class
	priority: number
end
declare class fopAc_ac_c
	actor_type: number
	actor_tag: create_tag_class
	draw_tag: create_tag_class
	sub_method: any
	heap: any
	eventInfo: dEvt_info_c
	tevStr: dKy_tevstr_c
	setID: number
	group: number
	cullType: number
	demoActorID: number
	argument: number
	carryType: number
	actor_status: number
	actor_condition: number
	parentActorID: number
	home: actor_place
	old: actor_place
	current: actor_place
	shape_angle: csXyz
	scale: cXyz
	speed: cXyz
	cullMtx: any
	cull: any
	cullSizeFar: number
	model: any
	jntCol: any
	speedF: number
	gravity: number
	maxFallSpeed: number
	eyePos: cXyz
	attention_info: actor_attention_types
	field_0x560: number
	health: number
	field_0x564: number
	field_0x565: number
	field_0x566: number
	field_0x567: number
	leaf_methods: any
	unk_0xBC: number
	unk_0xBD: number
	draw_priority: draw_priority_class
	type: number
	id: number
	name: number
	unk_0xA: number
	pause_flag: number
	state: state_class
	profname: number
	profile: any
	create_req: any
	layer_tag: layer_management_tag_class
	line_tag_: line_tag
	delete_tag: delete_tag_class
	priority: process_priority_class
	methods: any
	append: any
	parameters: number
	subtype: number
end
declare class layer_management_tag_class
	create_tag: create_tag_class
	layer: any
	node_list_id: number
	node_list_priority: number
end
declare class line_tag
	base: create_tag_class
	list_id: number
end
declare class node_class
	mpPrevNode: any
	mpData: any
	mpNextNode: any
end
declare class priority_id
	layer_id: number
	list_id: number
	list_priority: number
end
declare class process_method_tag_class
	create_tag: create_tag_class
	method: any
	data: any
end
declare class process_priority_class
	base: create_tag_class
	method_tag: process_method_tag_class
	queue_info: priority_id
	current_info: priority_id
end
declare class state_class
	init_state: number
	create_phase: number
end
