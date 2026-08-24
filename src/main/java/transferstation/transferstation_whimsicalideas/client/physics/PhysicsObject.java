package transferstation.transferstation_whimsicalideas.client.physics;

import net.minecraft.nbt.CompoundTag;
import net.minecraft.network.syncher.EntityDataAccessor;
import net.minecraft.network.syncher.EntityDataSerializers;
import net.minecraft.network.syncher.SynchedEntityData;
import net.minecraft.world.entity.Entity;
import net.minecraft.world.entity.EntityType;
import net.minecraft.world.entity.MobCategory;
import net.minecraft.world.level.Level;
import transferstation.transferstation_whimsicalideas.client.model.PhysicsBridge;

public class PhysicsObject extends Entity {
    private static final EntityDataAccessor<String> DATA_OBJECT_TYPE =
            SynchedEntityData.defineId(PhysicsObject.class, EntityDataSerializers.STRING);
    private static final EntityDataAccessor<Boolean> DATA_IS_STATIC =
            SynchedEntityData.defineId(PhysicsObject.class, EntityDataSerializers.BOOLEAN);
    private static final EntityDataAccessor<String> DATA_MATERIAL =
            SynchedEntityData.defineId(PhysicsObject.class, EntityDataSerializers.STRING);

    private long bodyId = -1;
    private PhysicsMaterial material = PhysicsMaterial.DEFAULT;

    public PhysicsObject(EntityType<?> type, Level level) {
        super(type, level);
    }

    @Override
    protected void defineSynchedData() {
        this.entityData.define(DATA_OBJECT_TYPE, "box");
        this.entityData.define(DATA_IS_STATIC, false);
        this.entityData.define(DATA_MATERIAL, "default");
    }

    @Override
    public void tick() {
        super.tick();
        if (!level().isClientSide) return;
        syncFromPhysics();
    }

    @Override
    protected void readAdditionalSaveData(CompoundTag tag) {
        if (tag.contains("ObjectType")) {
            this.entityData.set(DATA_OBJECT_TYPE, tag.getString("ObjectType"));
        }
        if (tag.contains("IsStatic")) {
            this.entityData.set(DATA_IS_STATIC, tag.getBoolean("IsStatic"));
        }
        if (tag.contains("Material")) {
            this.entityData.set(DATA_MATERIAL, tag.getString("Material"));
        }
    }

    @Override
    protected void addAdditionalSaveData(CompoundTag tag) {
        tag.putString("ObjectType", this.entityData.get(DATA_OBJECT_TYPE));
        tag.putBoolean("IsStatic", this.entityData.get(DATA_IS_STATIC));
        tag.putString("Material", this.entityData.get(DATA_MATERIAL));
    }

    public void initPhysics() {
        if (!PhysicsBridge.isAvailable() || level().isClientSide) return;

        String type = this.entityData.get(DATA_OBJECT_TYPE);
        boolean isStatic = this.entityData.get(DATA_IS_STATIC);
        this.material = PhysicsMaterial.get(this.entityData.get(DATA_MATERIAL));

        float mass = isStatic ? 0f : calculateMass(type);
        float[] shapeParams = getShapeParams(type);

        this.bodyId = PhysicsBridge.createRigidBodyWithShape(
                (float) this.getX(), (float) this.getY(), (float) this.getZ(),
                mass, getShapeType(type), shapeParams
        );

        if (this.bodyId != -1) {
            PhysicsBridge.applyMaterial(this.bodyId, this.material);
            PhysicsBridge.setBodyTag(this.bodyId, "physics_object:" + this.getUUID());
        }
    }

    private float calculateMass(String type) {
        return switch (type) {
            case "sphere" -> 3.0f;
            case "barrel" -> 4.0f;
            case "crate" -> 8.0f;
            case "rock" -> 6.0f;
            case "physics_sphere" -> 2.0f;
            default -> 5.0f; // box
        };
    }

    private float[] getShapeParams(String type) {
        return switch (type) {
            case "sphere", "rock", "physics_sphere" -> new float[]{0.5f};
            case "barrel" -> new float[]{0.3f, 0.8f};
            case "crate" -> new float[]{1.5f, 1.5f, 1.5f};
            default -> new float[]{1.0f, 1.0f, 1.0f}; // box
        };
    }

    private int getShapeType(String type) {
        return switch (type) {
            case "sphere", "rock", "physics_sphere" -> PhysicsBridge.SHAPE_SPHERE;
            case "barrel" -> PhysicsBridge.SHAPE_CAPSULE;
            default -> PhysicsBridge.SHAPE_BOX;
        };
    }

    private void syncFromPhysics() {
        if (this.bodyId == -1 || !PhysicsBridge.isAvailable()) return;

        float[] pos = PhysicsBridge.getPosition(this.bodyId);
        float[] rot = PhysicsBridge.getRotation(this.bodyId);

        this.setPosRaw(pos[0], pos[1], pos[2]);
        // 四元数转欧拉角（简化版）
        // 实际实现需要完整四元数转欧拉角
    }

    public void applyForce(float fx, float fy, float fz) {
        if (this.bodyId != -1 && PhysicsBridge.isAvailable()) {
            PhysicsBridge.applyImpulse(this.bodyId, fx, fy, fz);
        }
    }

    public void setVelocity(float vx, float vy, float vz) {
        if (this.bodyId != -1 && PhysicsBridge.isAvailable()) {
            PhysicsBridge.setVelocity(this.bodyId, vx, vy, vz);
        }
    }

    public long getBodyId() {
        return this.bodyId;
    }

    public boolean isStatic() {
        return this.entityData.get(DATA_IS_STATIC);
    }

    public String getObjectType() {
        return this.entityData.get(DATA_OBJECT_TYPE);
    }

    public PhysicsMaterial getMaterial() {
        return this.material;
    }

    public static EntityDataAccessor<String> getObjectTypeData() {
        return DATA_OBJECT_TYPE;
    }

    public static EntityDataAccessor<Boolean> getIsStaticData() {
        return DATA_IS_STATIC;
    }

    public static EntityDataAccessor<String> getMaterialData() {
        return DATA_MATERIAL;
    }

    @Override
    public void remove(RemovalReason reason) {
        if (this.bodyId != -1 && PhysicsBridge.isAvailable()) {
            PhysicsBridge.destroyRigidBody(this.bodyId);
            this.bodyId = -1;
        }
        super.remove(reason);
    }

    public static EntityType.Builder<PhysicsObject> createEntityType() {
        return EntityType.Builder.<PhysicsObject>of(PhysicsObject::new, MobCategory.MISC)
                .sized(0.5f, 0.5f)
                .clientTrackingRange(8)
                .updateInterval(2);
    }
}
