package transferstation.transferstation_whimsicalideas.entity;

import net.minecraft.client.renderer.entity.EntityRendererProvider;
import software.bernie.geckolib.renderer.GeoEntityRenderer;

public class ZhongyanShieldSoldierMaidRenderer extends GeoEntityRenderer<ZhongyanShieldSoldierMaidEntity> {
    public ZhongyanShieldSoldierMaidRenderer(EntityRendererProvider.Context ctx) {
        super(ctx, new ZhongyanShieldSoldierMaidModel());
        this.shadowRadius = 0.7f;
        withScale(0.6f);
    }
}
