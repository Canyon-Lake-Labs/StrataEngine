-- spawner.lua : drops a new physics cube every two seconds (max 12).
local timer = 0
local count = 0

function update(self, dt)
  timer = timer + dt
  if timer >= 2.0 and count < 12 then
    timer = 0
    count = count + 1
    local x, y, z = self:getWorldPosition()
    local cube = Scene.create("cube", "Spawned " .. count)
    if cube then cube:setPosition(x, y, z) end
  end
end
