package transferstation.transferstation_whimsicalideas.entity;

import net.minecraft.resources.ResourceLocation;
import software.bernie.geckolib.model.DefaultedEntityGeoModel;
import transferstation.transferstation_whimsicalideas.Transferstation_whimsicalideas;

public class ZhongyanShieldSoldierModel extends DefaultedEntityGeoModel<ZhongyanShieldSoldierEntity> {
    public ZhongyanShieldSoldierModel() {
        super(ResourceLocation.fromNamespaceAndPath(Transferstation_whimsicalideas.MODID, "zhongyan_shield_soldier"));
    }
}
