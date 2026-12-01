-- fps_controller.lua : first-person movement with a void respawn.
local speed = 5.0
local spawnX, spawnY, spawnZ = 0, 1.05, 4
local camera

function init(self)
  camera = Scene.find("Main Camera")
end

function update(self, dt)
  local x, y, z = self:getPosition()
  if y < -12 then
    self:setPosition(spawnX, spawnY, spawnZ)
    self:setVelocity(0, 0, 0)
    return
  end
  -- Match the camera/view yaw and keep the body upright. The camera is a child of
  -- the player, so forward() is the authoritative world view direction.
  local yawDeg = select(2, self:getRotation())
  local fx, fy, fz = 0, 0, 0
  if camera then fx, fy, fz = camera:forward() end
  if math.abs(fx) + math.abs(fz) > 1e-5 then
    yawDeg = math.deg(math.atan2(-fx, -fz))
  end
  self:setRotation(0, yawDeg, 0)
  local fwdIn, rightIn = 0, 0
  if Input.keyDown("w") then fwdIn = fwdIn + 1 end
  if Input.keyDown("s") then fwdIn = fwdIn - 1 end
  if Input.keyDown("d") then rightIn = rightIn + 1 end
  if Input.keyDown("a") then rightIn = rightIn - 1 end
  if Input.keyDown("left") then self:setRotation(0, (select(2, self:getRotation())) + 90 * dt, 0) end
  if Input.keyDown("right") then self:setRotation(0, (select(2, self:getRotation())) - 90 * dt, 0) end
  if fwdIn ~= 0 or rightIn ~= 0 then
    -- View-relative: camera forward is -Z at yaw 0 and yaw turns about +Y, so
    -- forward = (-sin, -cos) and right = (cos, -sin).
    local yaw = math.rad(yawDeg)
    local sx = rightIn * math.cos(yaw) - fwdIn * math.sin(yaw)
    local sz = -rightIn * math.sin(yaw) - fwdIn * math.cos(yaw)
    local len = math.sqrt(sx * sx + sz * sz)
    if len > 1 then sx, sz = sx / len, sz / len end
    self:setPosition(x + sx * speed * dt, y, z + sz * speed * dt)
  end
end
