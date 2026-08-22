package transferstation.transferstation_whimsicalideas.entity;

import net.minecraft.client.renderer.entity.EntityRendererProvider;
import software.bernie.geckolib.renderer.GeoEntityRenderer;

public class ZhongyanShieldSoldierRenderer extends GeoEntityRenderer<ZhongyanShieldSoldierEntity> {
    public ZhongyanShieldSoldierRenderer(EntityRendererProvider.Context ctx) {
        super(ctx, new ZhongyanShieldSoldierModel());
        this.shadowRadius = 0.7f;
        this.widthScale = 0.4f;
        this.heightScale = 0.4f;
    }
}
