# Реестр отпечатков Nuar → методы игры (статически, 2026-12-07)

Таблица из 272 дескрипторов в нагрузке (`0x2A36B58`, шаг 408 байт, функция доступа `sub_2717D30(индекс)`, заполняет `sub_2717210`). Каждый хранит FNV-1a64 по 16+ замаскированным инструкциям метода
(алгоритм `sub_270F240`). Резолвер: `tools/resolve_registry_all.py` (метаданные il2cpp + хеш против pinned `libunity.so` sha256 `9a2aaea4…59c7`); результат: `artifacts/registry/registry_all.json`.

* с отпечатком: **221** из 272; однозначно сопоставлено методу: **143**; неоднозначно (короткие геттеры/сеттеры Unity): 66; нет совпадения (в основном `ELF`-индексы 71–73, 123–125, 150–151, 186, 260–262 — это не методы il2cpp): 12; **пусто в файле: 51** (индексы 209–252, 254, 256–258, 269–271: приходят от загрузчика во время работы).
* Колонка «где используется» — функции `named.c`, которые вызывают `sub_2717D30(индекс)` (то есть резолвят этот метод).

| № | метод игры | RVA | сигнатура | функции Nuar, которые его резолвят |
|---|---|---|---|---|
| 0 | `pik::hry` | `0xad6da38` | `bool ()` |  |
| 1 | `dla::hry` | `0xad65c08` | `bool ()` |  |
| 2 | `tow::jod` | `0xab511a0` | `System.Threading.Tasks.ValueTask<bool> (string, byte[], string, System.Threading.CancellationToken)` | `sub_24F06A0` (:2435933) |
| 3 | `fcr::vibj` | `0x9d6e5d4` | `void ()` |  |
| 4 | `fcr::urbb` | `0x9d76718` | `void ()` |  |
| 5 | `lsj::vibj` | `0x9d61d80` | `void ()` |  |
| 6 | `lsj::OnTermination` | `0x9d72528` | `void (JetBrains.Lifetimes.Lifetime)` |  |
| 7 | `mrh::uusl` | `0xaecff10` | `void (Axlebolt.Standoff.Shared.Primitives.WeaponId, bool, bool, UnityEngine.Vector3, UnityEngine.Vector3, bool` | `sub_25D5ABC` (:2586899) |
| 8 | `mrh::LateTick` | `0xaecf894` | `void ()` | `sub_25D5ABC` (:2586899) |
| 9 | `tew::vhzb` | `0x9d6c664` | `void (age)` | `sub_25D5ABC` (:2586899) |
| 10 | `aha::belg` | `0x9d5fa1c` | `Axlebolt.Standoff.Gameplay.Components.Physic.PhysicParameters (Axlebolt.Standoff.Gameplay.Features.Weaponry.De` | `sub_25D5ABC` (:2586899) |
| 11 | `clk::vhjr` | `0x9d5a8c8` | `void ()` | `sub_25D5ABC` (:2586899) |
| 12 | `ojq::urhz` | `0x9d5c998` | `UnityEngine.Transform ()` | `sub_25D5ABC` (:2586899) |
| 13 | `afd::ouvu` | `0x96a8728` | `void (Axlebolt.NetCode.Framework.Abstractions.ExecuteTime)` | `sub_25D5ABC` (:2586899) |
| 14 | `uxf::ovbe` | `0xa4a3030` | `void ()` | `sub_260AAD4` (:2627864) |
| 15 | `tig::uxix` | `0xa3c0e24` | `void (Axlebolt.Standoff.Shared.Primitives.WeaponId, int, UnityEngine.Vector3, UnityEngine.Vector3)` | `sub_260AAD4` (:2627864) |
| 16 | `ubg::vhzb` | `0xa3af04c` | `void (eqf)` | `sub_274CA00` (:2880996) |
| 17 | `boe::upxb` | `0xa3a5160` | `bool (Axlebolt.Standoff.Shared.Primitives.WeaponId, lhp&)` | `sub_274CA00` (:2880996) |
| 18 | `weu::ukxb` | `0x945285c` | `Axlebolt.Standoff.Gameplay.WeaponMeta.Registry.WeaponMetaId (Axlebolt.Standoff.Gameplay.WeaponMeta.WeaponMetaD` | `sub_274CA00` (:2880996) |
| 19 | `weu::nxww` | `0x94523c8` | `void (Axlebolt.Standoff.Gameplay.WeaponMeta.Registry.WeaponMetaId, Axlebolt.Standoff.Gameplay.WeaponMeta.Weapo` | `sub_274CA00` (:2880996) |
| 20 | `weu::hkxl` | `0x9453ba4` | `bool (Axlebolt.Standoff.Gameplay.WeaponMeta.Registry.WeaponMetaId)` | `sub_274CA00` (:2880996) |
| 21 | `qnv::Write` | `0x83668cc` | `void (Axlebolt.NetCode.Serialization.Serializers.BinaryStream, Axlebolt.NetCode.Serialization.Abstractions.IBi` | `sub_27581E8` (:2890670) |
| 22 | `pje::gvez` | `0xa971ce4` | `void (System.Collections.Generic.List<Axlebolt.Standoff.UI.HUD.MVP.GameStatistics.PlayerStatisticData>, byte, ` | `sub_27581E8` (:2890670) |
| 23 | `tbs::vfkd` | `0xa940c3c` | `byte[] (Axlebolt.Standoff.Game.ConnectionUserData&)` | `sub_275476C` (:2887233) |
| 24 | `oeu::vdol` | `0xa4e8974` | `void (string)` |  |
| 25 | `oeu::LateTick` | `0xa4e70c8` | `void ()` |  |
| 26 | `kyy::iibt` | `0xa48803c` | `void ()` | `sub_267974C` (:2707487) |
| 31 | `dub::imfl` | `0x96b89c0` | `void (ojl&, System.ReadOnlySpan<wgh>, pqp)` |  |
| 32 | `kvj::bzbk` | `0x96b79d4` | `void (ojl&, pqp, System.ReadOnlySpan<wgh>)` |  |
| 33 | `taq::Write` | `0x8425944` | `void (Axlebolt.NetCode.Serialization.Serializers.BinaryStream, Axlebolt.NetCode.Serialization.Abstractions.IBi` | `sub_2516A20` (:2453035) |
| 34 | `xws::ovfa` | `0x84296b0` | `void (pqp)` | `sub_2516A20` (:2453035) |
| 35 | `qnv::owxq` | `0x8366a68` | `void (Axlebolt.NetCode.Serialization.Serializers.BinaryStream, Axlebolt.NetCode.Serialization.Abstractions.IBi` | `sub_2516A20` (:2453035) |
| 36 | `kvj::vmal` | `0x96b1e38` | `void (hhs)` |  |
| 37 | `agk::bzgu` | `0x96b96e8` | `void (float, hhs, wgh, tfc)` | `sub_2516A20` (:2453035) |
| 38 | `flt::ouyw` | `0xa4c6828` | `void (qas)` |  |
| 39 | `flt::vhzb` | `0xa4cc534` | `void (qas)` |  |
| 40 | `cvt::vhzb` | `0xaa0d3a0` | `void (nks)` |  |
| 41 | `cvt::ouyw` | `0xaa10574` | `void (nks)` |  |
| 43 | `flt::hmar` | `0xa4d12b4` | `void ()` |  |
| 44 | `rxc::pbok` | `0x96b5ee0` | `void (float)` | `sub_2515B44` (:2452461) |
| 45 | `bni::baqa` | `0xaa04cb4` | `void (UnityEngine.Vector3&, xws, float)` | `sub_2554CFC` (:2498960) |
| 62 | `UnityEngine.Physics::OverlapSphereNonAlloc` | `0x9011fb8` | `int (UnityEngine.Vector3, float, UnityEngine.Collider[], int, UnityEngine.QueryTriggerInteraction)` | `sub_2554CFC` (:2498960), `sub_26E9B10` (:2790716) |
| 65 | `System.Type::GetType` | `0x68d53c4` | `System.Type (string, bool, bool)` | `sub_2554CFC` (:2498960), `sub_26E9B10` (:2790716) |
| 67 | `System.Array::Clear` | `0x68d2b48` | `void (System.Array, int, int)` | `sub_2554CFC` (:2498960), `sub_26E9B10` (:2790716) |
| 68 | `System.Runtime.InteropServices.GCHandle::Alloc` | `0x69ceee8` | `System.Runtime.InteropServices.GCHandle (object)` | `sub_2554CFC` (:2498960), `sub_26E9B10` (:2790716) |
| 69 | `System.Runtime.InteropServices.GCHandle::Free` | `0x69d10a0` | `void ()` | `sub_2554CFC` (:2498960), `sub_26E9B10` (:2790716), `sub_27500A0` (:2883781) |
| 70 | `bni::oaow` | `0xa9fbe54` | `void (Axlebolt.NetCode.Framework.Abstractions.ExecuteTime, xws, UnityEngine.Vector3&)` | `sub_2554CFC` (:2498960) |
| 74 | `awa::oujm` | `0xa55889c` | `void ()` | `sub_261A4A4` (:2637293) |
| 78 | `Axlebolt.Standoff.Gameplay.Features.Weaponry.Definitions.WeaponBuiltIn.BombParameters::ofag` | `0x9668008` | `float (float)` | `sub_261A4A4` (:2637293) |
| 79 | `Axlebolt.Standoff.Gameplay.Features.Weaponry.Definitions.WeaponBuiltIn.BombParameters::hsab` | `0x9665a40` | `float (float)` | `sub_261A4A4` (:2637293) |
| 83 | `UnityEngine.Rendering.PostProcessing.TemporalAntialiasing::ConfigureJitteredProjectionMatrix` | `0xa0d41c8` | `void (UnityEngine.Rendering.PostProcessing.PostProcessRenderContext)` | `sub_2626E40` (:2645424) |
| 84 | `Axlebolt.Standoff.UI.HUD.MVP.PlayerControls.Components.SniperScopeComponent::alfg` | `0xa9c98e4` | `void ()` | `sub_262A580` (:2647703) |
| 86 | `zah::LateTick` | `0xaf50518` | `void ()` | `sub_262A580` (:2647703) |
| 89 | `UnityEngine.CanvasGroup::set_alpha` | `0x9032efc` | `void (float)` | `sub_262A2D8` (:2647623), `sub_262A580` (:2647703) |
| 93 | `UnityEngine.Animator::Update` | `0x84bf7a4` | `void (float)` | `sub_262A580` (:2647703) |
| 96 | `rjd::umdj` | `0xa4cc5e0` | `void (UnityEngine.Transform, yio)` | `sub_2628C40` (:2646581) |
| 97 | `rjd::umed` | `0xa4cf184` | `void (Axlebolt.Standoff.Content.Definitions.WeaponContent.GunSightViewParameters, yio)` | `sub_2628C40` (:2646581) |
| 98 | `wqv::azts` | `0xa49b0fc` | `void ()` | `sub_271A928` (:2836313) |
| 99 | `wqv::umrz` | `0xa49b07c` | `void (JetBrains.Lifetimes.Lifetime)` | `sub_271A928` (:2836313) |
| 100 | `hfu::nzne` | `0xa498bd4` | `void (Axlebolt.Standoff2.DLCSupport.Content.IContentPack<sig>, Axlebolt.Standoff2.DLCSupport.Content.IContentP` | `sub_271A928` (:2836313) |
| 101 | `wqv::OnTermination` | `0xa4a6c30` | `void (JetBrains.Lifetimes.Lifetime)` | `sub_271A928` (:2836313) |
| 103 | `aro::zzzs` | `0x7913ab8` | `Axlebolt.Standoff2.DLCSupport.Content.IContentPack<arz> (int)` | `sub_271A928` (:2836313) |
| 104 | `rkp::bdoe` | `0xb47cd80` | `void (xws)` | `sub_2678234` (:2706527) |
| 106 | `spr::LateTick` | `0xa4588c0` | `void ()` | `sub_2633154` (:2653543), `sub_267974C` (:2707487) |
| 107 | `cvt::.ctor` | `0xaa07bf8` | `void (wgh, erh, zic, vdd)` | `sub_2633154` (:2653543), `sub_267974C` (:2707487) |
| 108 | `xob::.ctor` | `0xa4900b4` | `void (wgh, erh, wyf, qzv, kfy, epj)` | `sub_2633154` (:2653543), `sub_267974C` (:2707487) |
| 110 | `ntp::vech` | `0xa4582d0` | `UnityEngine.Vector3 ()` | `sub_267974C` (:2707487) |
| 111 | `ntp::orcc` | `0xa454448` | `void (UnityEngine.Vector3)` | `sub_267974C` (:2707487) |
| 112 | `ada::Start` | `0xa94293c` | `void ()` | `sub_267974C` (:2707487) |
| 114 | `xbk::vfux` | `0xaf057dc` | `void (jft)` | `sub_267974C` (:2707487) |
| 115 | `ymu::vnpz` | `0x96b02c4` | `void (Axlebolt.NetCode.Framework.Abstractions.NetObjectId, wgh, JetBrains.Lifetimes.LifetimeDefinition)` | `sub_2633154` (:2653543), `sub_267974C` (:2707487) |
| 116 | `ymu::pasc` | `0x96bcf78` | `void (Axlebolt.NetCode.Framework.Abstractions.NetObjectId)` | `sub_2633154` (:2653543), `sub_267974C` (:2707487) |
| 118 | `lqr::baem` | `0xa49290c` | `eqf (wst, Axlebolt.NetCode.Framework.Abstractions.NetObjectId)` | `sub_2633154` (:2653543) |
| 119 | `clf::owzy` | `0x83774c0` | `System.Collections.Generic.IReadOnlyList<hgw> (cmb)` | `sub_267974C` (:2707487) |
| 122 | `lns::atui` | `0x842d1c8` | `bool (erh, hgw, wgh&)` | `sub_267974C` (:2707487) |
| 127 | `six::hrqv` | `0x966aa1c` | `bool (cma)` | `sub_267974C` (:2707487) |
| 128 | `boe::hpxl` | `0xa3a9ec0` | `lhp (cma)` | `sub_267974C` (:2707487) |
| 129 | `ahl::hsgz` | `0x9663da0` | `UnityEngine.Vector3 (Axlebolt.Standoff.Gameplay.Features.Weaponry.Data.WeaponContext, float, float)` | `sub_25F89F0` (:2614697), `sub_267974C` (:2707487) |
| 130 | `Axlebolt.Standoff.Gameplay.Features.Weaponry.Definitions.WeaponBuiltIn.GunParameters::get_Distance` | `0x966a160` | `float ()` | `sub_25F89F0` (:2614697), `sub_267974C` (:2707487) |
| 131 | `ziy::huof` | `0xa39d524` | `Axlebolt.Standoff.Gameplay.Features.HitBoxes.HitBoxCollider[] ()` | `sub_267974C` (:2707487) |
| 134 | `hit::hsfl` | `0x9661960` | `hit.MeleeHitCastState (Axlebolt.Standoff.Gameplay.Features.Weaponry.Data.WeaponContext&, pgw)` | `sub_267974C` (:2707487) |
| 135 | `UnityEngine.Physics::BoxCast` | `0x9012714` | `bool (UnityEngine.Vector3, UnityEngine.Vector3, UnityEngine.Vector3, UnityEngine.RaycastHit&, UnityEngine.Quat` | `sub_267974C` (:2707487) |
| 137 | `kfs::auwa` | `0xa885aa8` | `void (int, UnityEngine.Texture2D)` | `sub_2633154` (:2653543), `sub_267974C` (:2707487) |
| 138 | `kfs.AvatarSprite::Release` | `0xa887444` | `void ()` | `sub_2633154` (:2653543), `sub_267974C` (:2707487) |
| 139 | `ixn::.ctor` | `0xa454b6c` | `void (kfy, seb, hpc)` | `sub_2633154` (:2653543), `sub_267974C` (:2707487) |
| 140 | `ixn::oqxm` | `0xa4564f4` | `void (bool)` | `sub_267974C` (:2707487) |
| 141 | `xad::idvt` | `0xa454d54` | `oqk ()` | `sub_267974C` (:2707487) |
| 142 | `anu::bquu` | `0xa456e6c` | `void (UnityEngine.Renderer, UnityEngine.Color)` | `sub_267974C` (:2707487) |
| 143 | `lqg::hmij` | `0xa4ca6e8` | `void ()` | `sub_267974C` (:2707487) |
| 144 | `mee::abns` | `0xa4e2748` | `void (bool)` | `sub_267974C` (:2707487) |
| 149 | `rge::hgiz` | `0xa3cd6d8` | `Axlebolt.Standoff.Primitives.ValueTransform (Axlebolt.Standoff.Primitives.ValueTransform, Axlebolt.Standoff.Pr` | `sub_267974C` (:2707487) |
| 152 | `Axlebolt.Standoff.Gameplay.Features.Weaponry.HitCasting.PenetrationConfiguration::Install` | `0x965dd50` | `void (VContainer.IContainerBuilder)` | `sub_25F89F0` (:2614697) |
| 154 | `UnityEngine.Resources::FindObjectsOfTypeAll` | `0x6d5e624` | `UnityEngine.Object[] (System.Type)` | `sub_25F89F0` (:2614697) |
| 155 | `Axlebolt.Standoff.Gameplay.Features.Weaponry.HitCasting.SurfaceCaster::.ctor` | `0x965a008` | `void (UnityEngine.Ray, float, Axlebolt.Standoff.Gameplay.Features.Weaponry.HitCasting.PenetrationConfiguration` | `sub_25F89F0` (:2614697), `sub_2601B50` (:2621607), `sub_26020C8` (:2621821) |
| 156 | `Axlebolt.Standoff.Gameplay.Features.Weaponry.HitCasting.SurfaceCaster::bfem` | `0x965a078` | `Axlebolt.Standoff.Gameplay.Features.Weaponry.HitCasting.CastResult (int)` | `sub_25F89F0` (:2614697), `sub_2601B50` (:2621607), `sub_26020C8` (:2621821) |
| 157 | `Axlebolt.Standoff.Gameplay.Features.Weaponry.HitCasting.PenetrationConfiguration::hser` | `0x965a280` | `float (kgt, float)` | `sub_25F89F0` (:2614697) |
| 158 | `Axlebolt.Standoff.Gameplay.Features.Weaponry.Definitions.WeaponBuiltIn.GunParameters::get_Damage` | `0x96679c8` | `Axlebolt.Standoff.Gameplay.Features.Weaponry.Definitions.Parameters.WeaponDamage ()` | `sub_25F89F0` (:2614697) |
| 160 | `Axlebolt.Standoff.UI.HUD.GameHud.Grenades.BlindEffect.GrenadeBlindEffectView::tsbv` | `0xa9883a8` | `void (System.Collections.Generic.List<Axlebolt.Standoff.Gameplay.Grenade.Parts.Blind>)` | `sub_262E454` (:2650163) |
| 161 | `Axlebolt.Standoff.UI.HUD.GameHud.Grenades.Smoke.GrenadeSmokeEffectView::afei` | `0xa992fc4` | `void (System.Collections.Generic.Dictionary<Axlebolt.NetCode.Framework.Abstractions.NetObjectId, jno>)` | `sub_262E454` (:2650163) |
| 162 | `nlz::odsk` | `0x9d7208c` | `void ()` | `sub_262E454` (:2650163) |
| 163 | `ufb::bkaq` | `0xa3b3648` | `bool (Axlebolt.Standoff.Shared.Primitives.WeaponId, Axlebolt.Standoff.Primitives.ValueTransform, bool, float, ` | `sub_262E454` (:2650163) |
| 164 | `ufb::bjzw` | `0xa3c0d08` | `void (Axlebolt.Standoff.Gameplay.Effects.Grenade.DetonationEffect.GrenadeDetonationParticle, System.Collection` | `sub_262E454` (:2650163) |
| 165 | `ufb::okba` | `0xa3c9bbc` | `void (float)` | `sub_262E454` (:2650163) |
| 166 | `ufb::bnrg` | `0xa3c88f8` | `void ()` | `sub_262E454` (:2650163) |
| 168 | `Axlebolt.Standoff.UI.HUD.GameHud.Grenades.BlindEffect.GrenadeBlindEffectView::gsbl` | `0xa988248` | `void ()` | `sub_262E454` (:2650163) |
| 170 | `UnityEngine.ParticleSystem::Simulate` | `0x967e2c0` | `void (float, bool, bool, bool)` | `sub_262E454` (:2650163) |
| 175 | `gup::bacy` | `0xa4a0dec` | `void (bool, int, float)` | `sub_2619054` (:2636356) |
| 176 | `byn::hnav` | `0xa489654` | `void (Axlebolt.Standoff.Gameplay.Features.Damage.DamageData&)` | `sub_25E55C4` (:2599613) |
| 177 | `byn::unbf` | `0xa4958c0` | `bool (Axlebolt.Standoff.Gameplay.Features.Damage.DamageData&)` |  |
| 178 | `byn::ouoc` | `0xa495328` | `void (Axlebolt.NetCode.Framework.Abstractions.ExecuteTime)` | `sub_25E5384` (:2599543) |
| 179 | `byn::oabu` | `0xa4921dc` | `void (Axlebolt.Standoff.Gameplay.Features.Damage.DamageData&, Axlebolt.Standoff.Gameplay.Features.Damage.Consu` | `sub_25E5384` (:2599543) |
| 180 | `byn::babk` | `0xa495580` | `void (Axlebolt.Standoff.Gameplay.Features.Damage.ConsumerStats)` | `sub_25E5384` (:2599543) |
| 181 | `afd::ihth` | `0x96aaa44` | `void (tfc)` | `sub_25E55C4` (:2599613) |
| 182 | `uym::ihqf` | `0xa3aa664` | `void (ymd)` | `sub_25E55C4` (:2599613) |
| 183 | `mtk::omok` | `0xa4887bc` | `bool (yqu, byte)` | `sub_24FB644` (:2443026) |
| 184 | `fsc::hzrh` | `0xa488cd8` | `UnityEngine.Vector3 ()` | `sub_24FB644` (:2443026) |
| 185 | `vld::aclo` | `0xb3a3380` | `void (byte, float)` | `sub_24FB644` (:2443026) |
| 187 | `td::OnStart` | `0xab759bc` | `void (Axlebolt.Standoff2.Services.Matchmaking.Abstractions.Models.MatchConfirmationState)` | `sub_27500A0` (:2883781) |
| 188 | `td::kwu` | `0xab71f40` | `void (Axlebolt.Standoff2.Services.Matchmaking.Abstractions.Models.MatchConfirmationState)` | `sub_27500A0` (:2883781) |
| 189 | `td::okl` | `0xab78c44` | `void ()` | `sub_27500A0` (:2883781) |
| 190 | `td::hjd` | `0xab74fbc` | `System.Threading.Tasks.Task ()` | `sub_27500A0` (:2883781) |
| 191 | `UnityEngine.UI.Button::Press` | `0x8fe63a0` | `void ()` | `sub_27500A0` (:2883781) |
| 192 | `Axlebolt.Standoff2.Main.Matchmaking.Confirmation.MatchConfirmationPopupView::psw` | `0xab70650` | `JetBrains.Collections.Viewable.ISource<JetBrains.Core.Unit> ()` | `sub_27500A0` (:2883781) |
| 193 | `Axlebolt.Standoff2.Activities.Elements.AdvancedButton::Awake` | `0x98167e4` | `void ()` | `sub_27500A0` (:2883781) |
| 194 | `JetBrains.Lifetimes.Lifetime::get_IsAlive` | `0x70247e8` | `bool ()` | `sub_27500A0` (:2883781) |
| 195 | `System.Runtime.InteropServices.GCHandle::Alloc` | `0x69cc96c` | `System.Runtime.InteropServices.GCHandle (object, System.Runtime.InteropServices.GCHandleType)` | `sub_24EBD4C` (:2433489), `sub_27500A0` (:2883781), `sub_275476C` (:2887233) |
| 196 | `System.Runtime.InteropServices.GCHandle::get_Target` | `0x69d122c` | `object ()` | `sub_27500A0` (:2883781), `sub_95A0B4` (:24642) |
| 198 | `System.Threading.Tasks.Task::get_IsFaulted` | `0x6ac108c` | `bool ()` | `sub_27500A0` (:2883781) |
| 199 | `System.Threading.Tasks.Task::get_IsCanceled` | `0x6abddb4` | `bool ()` | `sub_27500A0` (:2883781) |
| 200 | `Axlebolt.Standoff2.Main.Matchmaking.Confirmation.MatchConfirmationPopupView::wue` | `0xab78504` | `void (System.TimeSpan)` | `sub_27500A0` (:2883781) |
| 201 | `JetBrains.Lifetimes.LifetimeDefinition::Terminate` | `0x7025e74` | `void ()` | `sub_27500A0` (:2883781) |
| 202 | `ahl::hsht` | `0x965a570` | `void (beg, System.Span<UnityEngine.Ray>&, Axlebolt.Standoff.Gameplay.Features.Weaponry.Data.WeaponContext&)` | `sub_2515B44` (:2452461) |
| 203 | `rax::ofug` | `0x965b074` | `void (Axlebolt.Standoff.Gameplay.Features.Weaponry.Data.WeaponContext&, bool)` | `sub_2515B44` (:2452461) |
| 204 | `SysIntegrity.SysIntegrityStarter::GetToken` | `0xa7e3318` | `System.Threading.Tasks.Task<string> (string)` | `sub_95A0B4` (:24642) |
| 205 | `SysIntegrity.SysIntegrityStarter.<GetToken>d__4::MoveNext` | `0xa7e8cb0` | `void ()` |  |
| 207 | `UnityEngine.UnitySynchronizationContext::ExecuteTasks` | `0x6d2d244` | `void ()` | `sub_95A0B4` (:24642) |
| 253 | `vwu::ishx` | `0x9aa2e88` | `string (Axlebolt.Bolt.Api.Exception.AuthRestrictedRpcException)` | `sub_24EBD4C` (:2433489) |
| 255 | `swb::lfp` | `0xad6786c` | `bool ()` |  |
| 259 | `rxc::iooz` | `0x96b41cc` | `void (float)` | `sub_2515B44` (:2452461) |
| 263 | `luh::vuud` | `0xa04ead4` | `System.Threading.Tasks.Task<rne> (JetBrains.Lifetimes.Lifetime, dko)` | `sub_24ECE68` (:2434227) |
| 264 | `sjd::cfim` | `0x9aa3334` | `string (int, long, string)` | `sub_24ECE68` (:2434227) |
| 266 | `cop.<OnPlayerBanned>d__7::MoveNext` | `0xa155a1c` | `void ()` |  |
| 267 | `anv.<ProcessPlayerIsBannedRpcException>d__29::MoveNext` | `0xabc4470` | `void ()` |  |

## Неоднозначные (несколько кандидатов с одинаковым хешем)

* 27: `its::hyir`, `Axlebolt.Standoff.Gameplay.Drop.Configurations.DropItemConfiguration::get_Prefab`
* 28: `fgb::hymn`, `fgb::uymd`
* 29: `fgb::uylj`, `fgb::hykz`, `fgb::uykp`
* 30: `fgb::uylj`, `fgb::hykz`, `fgb::uykp`
* 42: `kvj::vmbz`, `kvj::imav`, `rkq::bwng`
* 46: `UnityEngine.Component::get_transform`, `UnityEngine.Component::get_gameObject`
* 47: `UnityEngine.SpriteRenderer::get_sprite`, `UnityEngine.Sprite::get_texture`, `UnityEngine.Sprite::get_associatedAlphaSplitTexture`, `UnityEngine.Camera::get_targetTexture` …
* 48: `UnityEngine.RectTransform::get_rect`, `UnityEngine.Transform::get_position`, `UnityEngine.Transform::get_localPosition`, `UnityEngine.Transform::get_rotation` …
* 49: `UnityEngine.RectTransform::get_rect`, `UnityEngine.Transform::get_position`, `UnityEngine.Transform::get_localPosition`, `UnityEngine.Transform::get_rotation` …
* 50: `UnityEngine.RectTransform::get_rect`, `UnityEngine.Transform::get_position`, `UnityEngine.Transform::get_localPosition`, `UnityEngine.Transform::get_rotation` …
* 51: `UnityEngine.Sprite::GetSecondaryTextures`, `UnityEngine.Sprite::GetScriptableObjects`, `UnityEngine.Renderer::SetSharedMaterials`, `UnityEngine.Mesh::GetVertices` …
* 52: `UnityEngine.Component::GetComponentInChildren`, `UnityEngine.Component::GetComponentInParent`
* 53: `UnityEngine.GameObject::get_layer`, `UnityEngine.GameObject::get_active`, `UnityEngine.GameObject::get_activeSelf`, `UnityEngine.GameObject::get_activeInHierarchy` …
* 54: `UnityEngine.CapsuleCollider::get_radius`, `UnityEngine.CapsuleCollider::get_height`, `UnityEngine.CapsuleCollider::get_direction`, `UnityEngine.CharacterController::get_isGrounded` …
* 55: `UnityEngine.CapsuleCollider::get_radius`, `UnityEngine.CapsuleCollider::get_height`, `UnityEngine.CapsuleCollider::get_direction`, `UnityEngine.CharacterController::get_isGrounded` …
* 56: `UnityEngine.CapsuleCollider::get_radius`, `UnityEngine.CapsuleCollider::get_height`, `UnityEngine.CapsuleCollider::get_direction`, `UnityEngine.CharacterController::get_isGrounded` …
* 57: `UnityEngine.CapsuleCollider::get_radius`, `UnityEngine.CapsuleCollider::get_height`, `UnityEngine.CapsuleCollider::get_direction`, `UnityEngine.CharacterController::get_isGrounded` …
* 58: `UnityEngine.CapsuleCollider::get_radius`, `UnityEngine.CapsuleCollider::get_height`, `UnityEngine.CapsuleCollider::get_direction`, `UnityEngine.CharacterController::get_isGrounded` …
* 59: `UnityEngine.BoxCollider::get_center`, `UnityEngine.BoxCollider::get_size`, `UnityEngine.CapsuleCollider::get_center`, `UnityEngine.CharacterController::get_velocity` …
* 60: `UnityEngine.Object::DoesObjectWithInstanceIDExist`, `UnityEngine.Object::FindObjectFromInstanceID`, `UnityEngine.Object::FindObjectFromInstanceIDThreadSafe`, `UnityEngine.Object::ForceLoadFromInstanceID`
* 61: `UnityEngine.Physics::Raycast`, `UnityEngine.Physics::RaycastNonAlloc`, `UnityEngine.Physics::OverlapCapsuleNonAlloc`
* 63: `UnityEngine.Physics::Raycast`, `UnityEngine.Physics::RaycastNonAlloc`, `UnityEngine.Physics::OverlapCapsuleNonAlloc`
* 64: `Mono.RuntimeClassHandle::GetTypeFromClass`, `Mono.Security.Cryptography.KeyPairPersistence::_CanSecure`, `Mono.Security.Cryptography.KeyPairPersistence::_ProtectUser`, `Mono.Security.Cryptography.KeyPairPersistence::_ProtectMachine` …
* 66: `Mono.Security.Uri::IsHexEncoding`, `Mono.Security.Cryptography.PKCS1::I2OSP`, `Mono.Math.BigInteger.Kernel::modInverse`, `System.Char::ConvertToUtf32` …
* 75: `bsv::.ctor`, `tjc::.ctor`
* 76: `gdm::.ctor`, `tum::.ctor`, `wkb::.ctor`, `rcj::.ctor`
* 77: `lvc::ttsx`, `rcj::nghe`
* 80: `Unity.Profiling.LowLevel.Unsafe.ProfilerRecorderHandle::GetDescriptionInternal_Injected`, `Unity.Profiling.LowLevel.Unsafe.ProfilerUnsafeUtility::GetCategoryDescription_Injected`, `Unity.Profiling.LowLevel.Unsafe.ProfilerUnsafeUtility::GetOrCreateMemLabel_Injected`, `Unity.Burst.LowLevel.BurstCompilerService::CompileAsyncDelegateMethod_Injected` …
* 81: `Unity.Profiling.LowLevel.Unsafe.ProfilerRecorderHandle::GetDescriptionInternal_Injected`, `Unity.Profiling.LowLevel.Unsafe.ProfilerUnsafeUtility::GetCategoryDescription_Injected`, `Unity.Profiling.LowLevel.Unsafe.ProfilerUnsafeUtility::GetOrCreateMemLabel_Injected`, `Unity.Burst.LowLevel.BurstCompilerService::CompileAsyncDelegateMethod_Injected` …
* 82: `UnityEngine.Sprite::GetSecondaryTextureCount`, `UnityEngine.Sprite::GetPhysicsShapeCount`, `UnityEngine.Sprite::GetScriptableObjectsCount`, `UnityEngine.Camera::ResetProjectionMatrix` …
* 85: `mnx::uoff`, `bni::baom`
* 87: `UnityEngine.Animator::PlayInFixedTime`, `UnityEngine.Animator::Play`
* 88: `UnityEngine.CanvasGroup::get_alpha`, `UnityEngine.CanvasGroup::get_interactable`, `UnityEngine.CanvasGroup::get_blocksRaycasts`, `UnityEngine.CanvasGroup::get_ignoreParentGroups`
* 90: `UnityEngine.SpriteRenderer::set_adaptiveModeThreshold`, `UnityEngine.Camera::set_nearClipPlane`, `UnityEngine.Camera::set_farClipPlane`, `UnityEngine.Camera::set_fieldOfView` …
* 91: `UnityEngine.Animator::PlayInFixedTime`, `UnityEngine.Animator::Play`
* 92: `UnityEngine.Animator::HasState`, `UnityEngine.AvatarMask::SetHumanoidBodyPartActive`, `UnityEngine.AvatarMask::AddTransformPath`, `UnityEngine.AvatarMask::RemoveTransformPath`
* 94: `UnityEngine.Transform::get_eulerAngles`, `UnityEngine.Transform::get_localEulerAngles`
* 95: `UnityEngine.Quaternion::set_eulerAngles`, `UnityEngine.Transform::set_eulerAngles`, `UnityEngine.Transform::set_localEulerAngles`
* 102: `ybd::gnsj`, `aro::gmzx`
* 105: `sxr::.ctor`, `qre::.ctor`
* 109: `bnt::.ctor`, `rut::.ctor`
* 113: `ruz::CreateInstance`, `viq::CreateInstance`, `jlg::CreateInstance`, `myx::CreateInstance` …
* 117: `pgg::cbea`, `pgg::iodl`, `pgg::vodb`
* 120: `kuy::vkdf`, `clf::vkax`
* 121: `lns::hgun`, `ytc::atnk`
* 126: `Axlebolt.Standoff.Content.Definitions.WeaponDefinition::get_Name`, `Axlebolt.Standoff.Content.Definitions.FallbackDefinitions.FallbackAgentDefinition::get_CharacterEffects`
* 132: `Axlebolt.Standoff.Gameplay.Features.HitBoxes.HitBoxCollider::uupj`, `Axlebolt.Standoff.Gameplay.Features.HitBoxes.HitBoxCollider::huoz`, `Axlebolt.Standoff.Gameplay.Features.HitBoxes.HitBoxCollider::bhou`
* 133: `UnityEngine.Light::RemoveAllCommandBuffers`, `UnityEngine.Mesh::GetVertexAttributes`, `UnityEngine.Quaternion::Normalize`, `UnityEngine.Awaitable.AwaitableAsyncMethodBuilder::SetResult` …
* 136: `mik::.ctor`, `saw::.ctor`
* 145: `UnityEngine.Animation::get_playAutomatically`, `UnityEngine.Animation::get_wrapMode`, `UnityEngine.Animation::get_isPlaying`, `UnityEngine.Animation::get_animatePhysics` …
* 146: `UnityEngine.Animation::set_playAutomatically`, `UnityEngine.Animation::set_wrapMode`, `UnityEngine.Animation::set_animatePhysics`, `UnityEngine.Animation::set_updateMode` …
* 147: `UnityEngine.SpriteRenderer::get_drawMode`, `UnityEngine.SpriteRenderer::get_size`, `UnityEngine.SpriteRenderer::get_adaptiveModeThreshold`, `UnityEngine.SpriteRenderer::get_tileMode` …
* 148: `UnityEngine.SpriteRenderer::set_drawMode`, `UnityEngine.SpriteRenderer::set_tileMode`, `UnityEngine.SpriteRenderer::set_maskInteraction`, `UnityEngine.SpriteRenderer::set_flipX` …
* 153: `System.DateTime::FromFileTime`, `System.Type::GetType`, `System.IO.File::GetCreationTime`, `System.IO.File::GetLastWriteTime` …
* 159: `vlj::hsbp`, `Axlebolt.Standoff.Gameplay.Features.Weaponry.Definitions.Parameters.WeaponDamage::get_Impulse`, `Axlebolt.Standoff.Gameplay.Features.Weaponry.Definitions.Parameters.WeaponDamage::get_PenetrationPower`, `Axlebolt.Standoff.Gameplay.Features.Weaponry.Definitions.Parameters.WeaponDamage::get_ArmorPenetration` …
* 167: `UnityEngine.SpriteRenderer::set_drawMode`, `UnityEngine.SpriteRenderer::set_tileMode`, `UnityEngine.SpriteRenderer::set_maskInteraction`, `UnityEngine.SpriteRenderer::set_flipX` …
* 169: `Axlebolt.Standoff.UI.HUD.GameHud.Grenades.GrenadeStunEffectView::gsfh`, `Axlebolt.Standoff.UI.HUD.GameHud.Grenades.Smoke.GrenadeSmokeEffectView::tsed`
* 171: `UnityEngine.ParticleSystem::get_isPlaying`, `UnityEngine.ParticleSystem::get_isEmitting`, `UnityEngine.ParticleSystem::get_isStopped`, `UnityEngine.ParticleSystem::get_isPaused` …
* 172: `UnityEngine.ParticleSystem::Play`, `UnityEngine.ParticleSystem::Pause`, `UnityEngine.ParticleSystem::Clear`, `UnityEngine.ParticleSystem::IsAlive` …
* 173: `UnityEngine.ParticleSystem::get_isPlaying`, `UnityEngine.ParticleSystem::get_isEmitting`, `UnityEngine.ParticleSystem::get_isStopped`, `UnityEngine.ParticleSystem::get_isPaused` …
* 174: `UnityEngine.ParticleSystem::get_isPlaying`, `UnityEngine.ParticleSystem::get_isEmitting`, `UnityEngine.ParticleSystem::get_isStopped`, `UnityEngine.ParticleSystem::get_isPaused` …
* 197: `Mono.Globalization.Unicode.MSCompatUnicodeTable::get_IsReady`, `System.TimeZoneInfo::get_Local`, `System.TimeZoneInfo::get_Utc`, `System.DateTime::get_Today` …
* 206: `LargeImageNative::DownloadImage`, `SysIntegrity.SysIntegrityProvider::OnSuccess`
* 208: `System.Exception::.ctor`, `System.Collections.SortedList::.ctor`
* 265: `cop.<OnDeviceBanned>d__9::MoveNext`, `cop.<OnPlayerKicked>d__8::MoveNext`
* 268: `xwz::qul`, `xwz::uic`, `xwz::xvt`
