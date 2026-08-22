package transferstation.transferstation_whimsicalideas.entity;

import net.minecraft.resources.ResourceLocation;
import software.bernie.geckolib.model.GeoModel;
import transferstation.transferstation_whimsicalideas.Transferstation_whimsicalideas;

public class ZhongyanShieldSoldierModel extends GeoModel<ZhongyanShieldSoldierEntity> {
    private static final String MODID = Transferstation_whimsicalideas.MODID;

    @Override
    public ResourceLocation getModelResource(ZhongyanShieldSoldierEntity animatable) {
        return ResourceLocation.fromNamespaceAndPath(MODID, "geckolib/models/zhongyan_shield_soldier");
    }

    @Override
    public ResourceLocation getTextureResource(ZhongyanShieldSoldierEntity animatable) {
        return ResourceLocation.fromNamespaceAndPath(MODID, "geckolib/textures/zhongyan_shield_soldier");
    }

    @Override
    public ResourceLocation getAnimationResource(ZhongyanShieldSoldierEntity animatable) {
        return ResourceLocation.fromNamespaceAndPath(MODID, "geckolib/animations/zhongyan_shield_soldier");
    }
}
