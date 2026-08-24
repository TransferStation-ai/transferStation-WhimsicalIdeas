package transferstation.transferstation_whimsicalideas.client.physics;

import net.minecraft.world.entity.player.Player;
import net.minecraft.world.level.Level;
import net.minecraft.world.phys.Vec3;

import transferstation.transferstation_whimsicalideas.client.model.PhysicsBridge;

import java.util.Map;
import java.util.UUID;
import java.util.concurrent.ConcurrentHashMap;

public class PlayerPhysicsInteraction {
    private static final double REACH_DISTANCE = 5.0;
    private static final float PUSH_FORCE = 10.0f;
    private static final Map<UUID, PhysicsObject> heldObjects = new ConcurrentHashMap<>();

    public static PhysicsObject raycastToPhysicsObject(Player player, double reach) {
        Level level = player.level();
        Vec3 eyePos = player.getEyePosition();
        Vec3 lookVec = player.getViewVector(1.0f);
        Vec3 endPos = eyePos.add(lookVec.scale(reach));

        // 使用PhysicsBridge的射线检测
        float[] hit = PhysicsBridge.raycastFirst(
                (float) eyePos.x, (float) eyePos.y, (float) eyePos.z,
                (float) endPos.x, (float) endPos.y, (float) endPos.z
        );

        if (hit == null) return null;

        // 查找最近的物理对象
        Vec3 hitVec = new Vec3(hit[0], hit[1], hit[2]);
        PhysicsObject closest = null;
        double closestDist = Double.MAX_VALUE;

        for (PhysicsObject obj : PhysicsObjectManager.getNearby(hit[0], hit[1], hit[2], 2.0)) {
            double dist = obj.distanceToSqr(hitVec);
            if (dist < closestDist) {
                closestDist = dist;
                closest = obj;
            }
        }
        return closest;
    }

    public static void handleLeftClick(Player player, PhysicsObject object) {
        if (object == null || object.isStatic()) return;

        Vec3 lookVec = player.getViewVector(1.0f);
        object.applyForce(
                (float) lookVec.x * PUSH_FORCE,
                (float) lookVec.y * PUSH_FORCE,
                (float) lookVec.z * PUSH_FORCE
        );
    }

    public static void handleRightClick(Player player, PhysicsObject object) {
        if (object == null) return;

        UUID playerUUID = player.getUUID();
        if (heldObjects.containsKey(playerUUID)) {
            // 放下对象
            PhysicsObject held = heldObjects.remove(playerUUID);
            if (held != null && !held.isRemoved()) {
                held.setNoGravity(false);
            }
        } else {
            // 拾取对象
            if (!object.isStatic()) {
                heldObjects.put(playerUUID, object);
                object.setNoGravity(true);
                object.setVelocity(0, 0, 0);
            }
        }
    }

    public static void handleThrow(Player player, PhysicsObject object, float force) {
        if (object == null || object.isStatic()) return;

        Vec3 lookVec = player.getViewVector(1.0f);
        object.setNoGravity(false);
        object.setVelocity(
                (float) lookVec.x * force,
                (float) lookVec.y * force + 2.0f,
                (float) lookVec.z * force
        );
    }

    public static boolean isHoldingObject(Player player) {
        return heldObjects.containsKey(player.getUUID());
    }

    public static PhysicsObject getHeldObject(Player player) {
        return heldObjects.get(player.getUUID());
    }

    public static void tick() {
        // 更新被持有对象的位置
        for (Map.Entry<UUID, PhysicsObject> entry : heldObjects.entrySet()) {
            PhysicsObject obj = entry.getValue();
            if (obj == null || obj.isRemoved()) {
                heldObjects.remove(entry.getKey());
                continue;
            }
            // 查找玩家并更新位置
            // 需要从world获取player，这里简化处理
        }
    }
}
