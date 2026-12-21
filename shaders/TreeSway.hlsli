// The foot of a tree is the instance origin in every pass. Gusts fade
// continuously between 80 and 140 metres. Stem bend survives the fade.
void treeSway(inout QuenchVertexIn v, InstanceData instance, bool filtered) {
    const float3 base = mul(instance.model, float4(0,0,0,1)).xyz;
    const float height = instance.custom.x;
    const float2 mean = quenchFrame.windAir.zw;
    float wood = instance.custom.y;
    [branch] if (!filtered) {
        const float speed = quenchFrame.windSpeed.x * quenchWindProfile(base.y+height,quenchFrame.windSpeed.y);
        const float gust = sin(dot(base.xz - 0.6*quenchFrame.windAir.xy,mean)*0.079);
        wood = quenchTreeBend(speed,instance.custom.y,gust);
    }
    float3 offset = mul((float3x3)instance.model,v.position);
    float3 n = mul((float3x3)instance.normalMatrix,v.normal);
    quenchTreeStem(offset,n,mean,height,wood);
    const float load = instance.custom.z;
    // Both factors multiply the branch displacement. Stems still move
    // outside the near field, but there is no need to evaluate both waves.
    const float3 eye = base - quenchFrame.cameraPos.xyz;
    const float range2 = dot(eye,eye);
    [branch] if (range2 < 19600.0 && load > 0.0) {
        const float phaseBase = dot(base.xz,float2(0.37,0.28));
        quenchTreeBranches(offset,mean,height,load,phaseBase,1.0-smoothstep(6400.0,19600.0,range2));
    }
    v.position = mul(offset,(float3x3)instance.normalMatrix);
    v.normal = mul(n,(float3x3)instance.model);
}
