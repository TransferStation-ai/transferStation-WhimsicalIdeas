package transferstation.transferstation_whimsicalideas.client.physics;

import com.mojang.logging.LogUtils;
import net.minecraft.core.BlockPos;
import net.minecraft.world.entity.Entity;
import net.minecraft.world.entity.EntityType;
import net.minecraft.world.level.Level;
import org.slf4j.Logger;
import transferstation.transferstation_whimsicalideas.client.model.NpcModelRegistry;

import java.util.*;
import java.util.concurrent.ConcurrentHashMap;

public class PhysicsObjectManager {
    private static final Logger LOGGER = LogUtils.getLogger();
    private static final Map<UUID, PhysicsObject> activeObjects = new ConcurrentHashMap<>();
    private static final int MAX_OBJECTS = 100;

    public static PhysicsObject spawnObject(String type, BlockPos pos, PhysicsMaterial material, Level level) {
        if (activeObjects.size() >= MAX_OBJECTS) {
            LOGGER.warn("[PhysicsObjectManager] Max object limit reached ({})", MAX_OBJECTS);
            return null;
        }

        EntityType<PhysicsObject> entityType = NpcModelRegistry.getPhysicsObjectType();
        if (entityType == null) {
            LOGGER.error("[PhysicsObjectManager] PhysicsObject entity type not registered");
            return null;
        }

        PhysicsObject obj = entityType.create(level);
        if (obj == null) return null;

        obj.setPosRaw(pos.getX() + 0.5, pos.getY() + 0.5, pos.getZ() + 0.5);
        obj.getEntityData().set(PhysicsObject.getObjectTypeData(), type);
        obj.getEntityData().set(PhysicsObject.getIsStaticData(), false);
        obj.getEntityData().set(PhysicsObject.getMaterialData(), material.getName());

        level.addFreshEntity(obj);
        obj.initPhysics();
        activeObjects.put(obj.getUUID(), obj);

        LOGGER.info("[PhysicsObjectManager] Spawned {} at ({}, {}, {})", type, pos.getX(), pos.getY(), pos.getZ());
        return obj;
    }

    public static void removeObject(UUID uuid) {
        PhysicsObject obj = activeObjects.remove(uuid);
        if (obj != null) {
            obj.discard();
        }
    }

    public static void tick() {
        activeObjects.values().removeIf(Entity::isRemoved);
    }

    public static List<PhysicsObject> getNearby(double x, double y, double z, double radius) {
        List<PhysicsObject> result = new ArrayList<>();
        double radiusSq = radius * radius;

        for (PhysicsObject obj : activeObjects.values()) {
            if (obj.isRemoved()) continue;
            double dx = obj.getX() - x;
            double dy = obj.getY() - y;
            double dz = obj.getZ() - z;
            if (dx * dx + dy * dy + dz * dz <= radiusSq) {
                result.add(obj);
            }
        }
        return result;
    }

    public static Collection<PhysicsObject> getAllObjects() {
        return Collections.unmodifiableCollection(activeObjects.values());
    }

    public static void clearAll() {
        for (PhysicsObject obj : activeObjects.values()) {
            obj.discard();
        }
        activeObjects.clear();
        LOGGER.info("[PhysicsObjectManager] Cleared all physics objects");
    }

    public static int getActiveCount() {
        return activeObjects.size();
    }
}
