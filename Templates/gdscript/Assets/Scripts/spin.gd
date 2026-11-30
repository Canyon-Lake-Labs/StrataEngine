extends Node

@export var speed: float = 45.0

func _ready():
    print("GDScript ready: " + self.get_name())

func _process(delta):
    self.rotate_y(speed * delta)

func _physics_process(delta):
    # Add movement or force code here.
    pass
