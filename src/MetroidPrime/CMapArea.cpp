#ifdef TARGET_PC
#include "port_map_batch.h"
#endif
#include "MetroidPrime/CMapArea.hpp"

#include "MetroidPrime/CMappableObject.hpp"
#include "MetroidPrime/CMemoryDrawEnum.hpp"
#include "MetroidPrime/IGameArea.hpp"
#include "MetroidPrime/IWorld.hpp"
#include "MetroidPrime/Tweaks/CTweakAutoMapper.hpp"

#include "Kyoto/Alloc/CCallStack.hpp"
#include "Kyoto/Alloc/CMemory.hpp"
#include "Kyoto/CFactoryMgr.hpp"
#include "Kyoto/CFrameDelayedKiller.hpp"
#include "Kyoto/CResFactory.hpp"
#include "Kyoto/Graphics/CColor.hpp"
#include "Kyoto/Graphics/CGX.hpp"
#include "Kyoto/Graphics/CGraphics.hpp"
#include "Kyoto/Graphics/CLight.hpp"
#include "Kyoto/Streams/CInputStream.hpp"
#include "Kyoto/Streams/CMemoryStreamOut.hpp"

#include <dolphin/gx.h>
#include <dolphin/mtx.h>
#include <dolphin/os.h>

static Mtx sViewMtx;

#ifdef TARGET_PC
#include <stdio.h>
#include <string.h>

static const int kDiscSurfaceSize = 0x20;
// The MAPA being constructed, for the refusal line (FMapAreaFactory sets it).
static CAssetId sPortLoadingMapArea = kInvalidAssetId;

static uint ReadBigU32(const uchar* p) {
  return (uint(p[0]) << 24) | (uint(p[1]) << 16) | (uint(p[2]) << 8) | uint(p[3]);
}

static float ReadBigFloat(const uchar* p) {
  const uint bits = ReadBigU32(p);
  float value;
  memcpy(&value, &bits, sizeof(value));
  return value;
}

static int SwapWordInPlace(int* word) {
  *word = CBasics::SwapBytes(*word);
  return *word;
}

// Builds a host surface from its disc record (normal, centroid, two offsets into buf) and
// converts the primitive/count words it points at to host order; vertex index bytes stay as is.
void CMapArea::BuildHostSurface(CMapAreaSurface& surf, const uchar* rec, uchar* buf) {
  surf.mNormal = CVector3f(ReadBigFloat(rec), ReadBigFloat(rec + 4), ReadBigFloat(rec + 8));
  surf.mCentroid =
      CVector3f(ReadBigFloat(rec + 12), ReadBigFloat(rec + 16), ReadBigFloat(rec + 20));
  int* surface = reinterpret_cast< int* >(buf + ReadBigU32(rec + 24));
  int* outline = reinterpret_cast< int* >(buf + ReadBigU32(rec + 28));
  surf.mSurfOffset = surface;
  surf.mOutlineOffset = outline;

  const int numSurfaces = SwapWordInPlace(surface++);
  for (int i = 0; i < numSurfaces; ++i) {
    SwapWordInPlace(surface++);
    const int numVertices = SwapWordInPlace(surface++);
    surface += ((numVertices + 3) & ~3) / 4;
  }
  const int numOutlines = SwapWordInPlace(outline++);
  for (int i = 0; i < numOutlines; ++i) {
    const int numVertices = SwapWordInPlace(outline++);
    outline += ((numVertices + 3) & ~3) / 4;
  }
}
#endif

CMapArea::CMapArea(CInputStream& in, uint size)
: mMagic(in.ReadInt32())
, mVersion(in.ReadInt32())
, mFlags(in.ReadInt32())
, mVisibilityMode(static_cast< EVisMode >(in.ReadInt32()))
, mBox(in)
, mMapAdjustment(mVersion >= 3 ? CVector3f(in) : CVector3f::Zero())
, mMappableObjCount(in.ReadInt32())
, mVertexCount(in.ReadInt32())
, mSurfaceCount(in.ReadInt32()) {
#ifdef TARGET_PC
  // The counts come from the resource: refuse one too small for what it claims (it then has no
  // objects, vertices or surfaces) rather than read past its buffer.
  const uint headerSize = mVersion >= 3 ? 64 : 52;
  const unsigned long long needed = headerSize +
                                    static_cast< unsigned long long >(mMappableObjCount) *
                                        sizeof(CMappableObject) +
                                    static_cast< unsigned long long >(mVertexCount) * 12ull +
                                    static_cast< unsigned long long >(mSurfaceCount) *
                                        kDiscSurfaceSize;
  if (size < headerSize || mMappableObjCount < 0 || mVertexCount < 0 || mSurfaceCount < 0 ||
      needed > size) {
    fprintf(stderr,
            "[res] MAPA 0x%08X: %u bytes claim %d objects, %d vertices, %d surfaces (%llu bytes); "
            "drawing nothing\n",
            static_cast< uint >(sPortLoadingMapArea), size, mMappableObjCount, mVertexCount,
            mSurfaceCount, needed);
    mMappableObjCount = 0;
    mVertexCount = 0;
    mSurfaceCount = 0;
    if (size < headerSize) {
      size = headerSize;
    }
  }
#endif
  mSize = size - 52;
  if (mVersion >= 3) {
    mSize -= 12;
  }
  mBuf = rs_new uchar[mSize];
  in.Get(mBuf.get(), mSize);
  PostConstruct();
  BuildDisplayLists();

  DCFlushRange(mVertexStart, mVertexCount * 0xc);
  CMemoryDrawEnum::AddWorldMemory(sizeof(*this) + mSize + mRenderBufSize);
}

CMapArea::~CMapArea() {
  CMemoryDrawEnum::SubtractWorldMemory(sizeof(*this) + mSize + mRenderBufSize);
  CFrameDelayedKiller::ScheduleDeletion(CFrameDelayedKiller::kWhichFrame_NextFrame, mBuf.release());
  CFrameDelayedKiller::ScheduleDeletion(CFrameDelayedKiller::kWhichFrame_NextFrame,
                                        mRenderBuf.release());
#ifdef TARGET_PC
  CFrameDelayedKiller::ScheduleDeletion(CFrameDelayedKiller::kWhichFrame_NextFrame,
                                        mHostSurfaces.release());
#endif
}

void CMapArea::PostConstruct() {
  uchar* moStart = mBuf.get();
  mMoStart = reinterpret_cast< CMappableObject* >(mBuf.get());
  moStart += mMappableObjCount * sizeof(CMappableObject);
  mVertexStart = reinterpret_cast< CVector3f* >(moStart);
  moStart += mVertexCount * sizeof(CVector3f);
#ifdef TARGET_PC
  const uchar* discSurfaces = moStart;
  mHostSurfaces = rs_new uchar[mSurfaceCount * sizeof(CMapAreaSurface)];
  mSurfaceStart = reinterpret_cast< CMapAreaSurface* >(mHostSurfaces.get());
#else
  mSurfaceStart = reinterpret_cast< CMapAreaSurface* >(moStart);
#endif

  for (int i = 0; i < mMappableObjCount; ++i) {
    mMoStart[i].PostConstruct(mBuf.get());
  }
  float* floatStart = reinterpret_cast< float* >(mVertexStart);
  for (int i = 0; i < mVertexCount * 3; ++i) {
    floatStart[i] = CBasics::SwapBytes(floatStart[i]);
  }
#ifdef TARGET_PC
  for (int i = 0; i < mSurfaceCount; ++i) {
    BuildHostSurface(mSurfaceStart[i], discSurfaces + i * kDiscSurfaceSize, mBuf.get());
    mSurfaceStart[i].mVertexArraySize = mVertexCount * sizeof(CVector3f);
  }
#else
  for (int i = 0; i < mSurfaceCount; ++i) {
    mSurfaceStart[i].PostConstruct(mBuf.get());
  }
#endif
}

void CMapArea::BuildDisplayLists() {
  mSurfaceDisplayListSize = 0;
  mOutlineDisplayListSize = 0;

  int numDoors = 0;
  for (int i = 0; i < mMappableObjCount; ++i) {
    if (CMappableObject::IsDoorType(mMoStart[i].GetType())) {
      ++numDoors;
    }
  }

  for (int i = 0; i < mSurfaceCount; ++i) {
    const CMapAreaSurface& surf = mSurfaceStart[i];
    const int* surface = surf.mSurfOffset;

    int numSurfaces = *surface++;
    for (int j = 0; j < numSurfaces; ++j) {
      surface++;
      int numVertices = *surface++;
      surface += ((numVertices + 3) & ~3) / 4;
      mSurfaceDisplayListSize += 2;
      mSurfaceDisplayListSize += 2;
      mSurfaceDisplayListSize += numVertices * 2;
    }

    const int* outline = surf.mOutlineOffset;
    int numOutlines = *outline++;
    for (int j = 0; j < numOutlines; ++j) {
      int numVertices = *outline++;
      outline += ((numVertices + 3) & ~3) / 4;
      mOutlineDisplayListSize += 2;
      mOutlineDisplayListSize += 2;
      mOutlineDisplayListSize += numVertices;
    }
  }

  mDoorVerticesSize = (numDoors * sizeof(CMappableObject::skDoorVerts) + 31) & ~31;
  mSurfaceNormalsSize = (mSurfaceCount * sizeof(CVector3f) + 31) & ~31;
  mSurfaceDisplayListSize = (mSurfaceDisplayListSize + 31) & ~31;
  mOutlineDisplayListSize = (mOutlineDisplayListSize + 31) & ~31;
  mRenderBufSize = mDoorVerticesSize + mSurfaceNormalsSize + mSurfaceDisplayListSize +
                   mOutlineDisplayListSize;
  mRenderBuf = static_cast< uchar* >(CMemory::Alloc(mRenderBufSize, IAllocator::kHI_RoundUpLen,
                                                    IAllocator::kSC_Unk1, IAllocator::kTP_Heap,
                                                    CCallStack(-1, "??(??)")));

  CMemoryStreamOut out(mRenderBuf.get(), mRenderBufSize);
  mDoorVertices = mRenderBuf.get();
  mSurfaceNormals = mDoorVertices + mDoorVerticesSize;
  mSurfaceDisplayList = mSurfaceNormals + mSurfaceNormalsSize;

  for (int i = 0; i < mMappableObjCount; ++i) {
    const CMappableObject& obj = mMoStart[i];
    if (CMappableObject::IsDoorType(obj.GetType())) {
      const CTransform4f& xf = obj.GetTransform();
      for (const CVector3f* v = CMappableObject::skDoorVerts;
           v != CMappableObject::skDoorVerts + 8; ++v) {
        (mMapAdjustment + xf * *v).PutTo(out);
      }
    }
  }
  while (out.GetWrittenBytes() & 31) {
    out.WriteUint8(0);
  }

  for (int i = 0; i < mSurfaceCount; ++i) {
    mSurfaceStart[i].GetNormal().PutTo(out);
  }
  while (out.GetWrittenBytes() & 31) {
    out.WriteUint8(0);
  }

  for (int i = 0; i < mSurfaceCount; ++i) {
    const uchar normalIdx = i;
    int numSurfaces = *mSurfaceStart[i].mSurfOffset;
    const int* surface = &mSurfaceStart[i].mSurfOffset[1];
    for (int j = 0; j < numSurfaces; ++j) {
      uint primitive = *surface++;
      int numVertices = *surface++;
      const uchar* data = reinterpret_cast< const uchar* >(surface);
      surface += ((numVertices + 3) & ~3) / 4;

      out.WriteUint8(0);
      out.WriteUint8(primitive);
      out.WriteShort(numVertices);
      for (int v = 0; v < numVertices; ++v) {
        out.WriteUint8(data[v]);
        out.WriteUint8(normalIdx);
      }
    }
  }
  while (out.GetWrittenBytes() & 31) {
    out.WriteUint8(0);
  }

  mOutlineDisplayList = mSurfaceDisplayList + mSurfaceDisplayListSize;
  for (int i = 0; i < mSurfaceCount; ++i) {
    int numOutlines = *mSurfaceStart[i].mOutlineOffset;
    const int* outline = &mSurfaceStart[i].mOutlineOffset[1];
    for (int j = 0; j < numOutlines; ++j) {
      int numVertices = *outline++;
      const uchar* data = reinterpret_cast< const uchar* >(outline);
      outline += ((numVertices + 3) & ~3) / 4;

      out.WriteUint8(0);
      out.WriteUint8(GX_LINESTRIP | GX_VTXFMT0);
      out.WriteShort(numVertices);
      out.Put(data, numVertices);
    }
  }
  while (out.GetWrittenBytes() & 31) {
    out.WriteUint8(0);
  }
}

bool CMapArea::IsInDarkWorld() const { return mFlags & 1; }

bool CMapArea::GetIsVisibleToAutoMapper(bool worldVis, bool areaVis) const {
  switch (mVisibilityMode) {
  case kVM_Always:
    return true;
  case kVM_MapStationOrVisit:
    return worldVis || areaVis;
  case kVM_Visit:
    return areaVis;
  case kVM_Never:
    return false;
  default:
    return true;
  }
}

CVector3f CMapArea::GetAreaCenterPoint() const { return mBox.GetCenterPoint(); }

void CMapArea::CMapAreaSurface::PostConstruct(const void* buf) {
  mSurfOffset = reinterpret_cast< const int* >(static_cast< const uchar* >(buf) +
#ifdef TARGET_PC
                                               reinterpret_cast< uintptr_t >(mSurfOffset)
#else
                                               reinterpret_cast< uint >(mSurfOffset)
#endif
  );
  mOutlineOffset = reinterpret_cast< const int* >(static_cast< const uchar* >(buf) +
#ifdef TARGET_PC
                                                  reinterpret_cast< uintptr_t >(mOutlineOffset)
#else
                                                  reinterpret_cast< uint >(mOutlineOffset)
#endif
  );

  int numSurfaces = CBasics::SwapBytes(*mSurfOffset);
  const int* surfOffset = mSurfOffset + 1;
  for (int i = 0; i < numSurfaces; ++i) {
    int numVertices = CBasics::SwapBytes(*++surfOffset);
    surfOffset++; // skip primitive type
    surfOffset += ((numVertices + 3) & ~3) / 4;
  }

  int numOutlines = CBasics::SwapBytes(*mOutlineOffset);
  const int* outlineOffset = mOutlineOffset + 1;
  for (int i = 0; i < numOutlines; ++i) {
    int numVertices = CBasics::SwapBytes(*outlineOffset++);
    outlineOffset += ((numVertices + 3) & ~3) / 4;
  }
}

void CMapArea::CMapAreaSurface::Draw(const CVector3f* verts, const CColor& surfColor,
                                     const CColor& lineColor, float lineWidth) const {
  bool hasSurfAlpha = surfColor.GetAlpha() > 0.0f;
  bool hasLineAlpha = lineColor.GetAlpha() > 0.0f;
  int numSurfaces = *mSurfOffset;
  int numOutlines = *mOutlineOffset;
  if (verts) {
#ifdef TARGET_PC
    // The area's vertices are host-order (PostConstruct swaps them), so they need the native path
    // and their real size: the guest SetArray passes 0 and marks the data big-endian, and the map
    // then drew as a fan of stretched lines.
    CGX::SetArrayNative(GX_VA_POS, verts, mVertexArraySize, sizeof(CVector3f));
#else
    CGX::SetArray(GX_VA_POS, verts, sizeof(CVector3f));
#endif
  }
  if (hasSurfAlpha) {
    CGX::SetTevKColor(GX_KCOLOR0, surfColor.GetGXColor());
    const int* surface = &mSurfOffset[1];
    for (int i = 0; i < numSurfaces; ++i) {
      GXPrimitive primType = static_cast< GXPrimitive >(*surface++);
      int numVertices = *surface++;
      const uchar* data = reinterpret_cast< const uchar* >(surface);
      surface += ((numVertices + 3) & ~3) / 4;

      CGX::Begin(primType, GX_VTXFMT0, numVertices);
      for (int v = 0; v < numVertices; ++v) {
        GXPosition1x8(data[v]);
      }
      CGX::End();
    }
  }
  if (hasLineAlpha) {
    bool thickLine = lineWidth > 1.f;
    for (int j = 0; j < (thickLine ? 1 : 0) + 1; ++j) {
      const int* outline = &mOutlineOffset[1];

      if (thickLine) {
        CGraphics::SetLineWidth(lineWidth - j, kTO_One);
      }
      CGX::SetTevKColor(GX_KCOLOR0,
                        lineColor.WithAlphaModulatedBy(thickLine ? 0.5f : 1.0f).GetGXColor());

      for (int i = 0; i < numOutlines; ++i) {
        int numVertices = *outline++;
        const uchar* data = reinterpret_cast< const uchar* >(outline);
        outline += ((numVertices + 3) & ~3) / 4;

        CGX::Begin(GX_LINESTRIP, GX_VTXFMT0, numVertices);
        for (int v = 0; v < numVertices; ++v) {
          GXPosition1x8(data[v]);
        }
        CGX::End();
      }
    }
  }
}

#ifdef TARGET_PC
// Port: preserve each sorted surface's fill/outline order in one vertex stream.
bool CMapArea::CMapAreaSurface::AppendToBatch(
    PortMapBatch::Geometry& batch, const CVector3f* verts,
    const CTransform4f& areaTransform, const CColor& surfColor, const CColor& lineColor,
    float lineWidth) const {
  const uint vertexCount = mVertexArraySize / sizeof(CVector3f);
  using PortMapBatch::Primitive;
  const auto primitiveFor = [](uint value, Primitive& primitive) {
    switch (value) {
    case GX_TRIANGLES: primitive = Primitive::Triangles; return true;
    case GX_TRIANGLESTRIP: primitive = Primitive::Strip; return true;
    case GX_TRIANGLEFAN: primitive = Primitive::Fan; return true;
    case GX_QUADS: primitive = Primitive::Quads; return true;
    default: return false;
    }
  };
  const int numSurfaces = *mSurfOffset;
  const int numOutlines = *mOutlineOffset;
  // Validate before appending anything: fallback must not draw a partial face twice.
  for (int outlines = 0; outlines < 2; ++outlines) {
    const int* cursor = outlines ? mOutlineOffset + 1 : mSurfOffset + 1;
    for (int i = 0; i < (outlines ? numOutlines : numSurfaces); ++i) {
      Primitive primitive;
      if (!outlines && !primitiveFor(static_cast<uint>(*cursor++), primitive)) {
        return false;
      }
      const int count = *cursor++;
      if (count < 0 || count > 65535) { return false; }
      const uchar* indices = reinterpret_cast<const uchar*>(cursor);
      for (int v = 0; v < count; ++v) {
        if (indices[v] >= vertexCount) { return false; }
      }
      cursor += ((count + 3) & ~3) / 4;
    }
  }
  const auto rgba = [](const CColor& color) {
    const GXColor gx = color.GetGXColor();
    return PortMapBatch::Color{gx.r, gx.g, gx.b, gx.a};
  };
  static std::vector<PortMapBatch::Position> points; // game thread, kept across calls
  const auto readPoints = [&](const int*& cursor, int count) {
    const uchar* indices = reinterpret_cast<const uchar*>(cursor);
    points.clear();
    points.reserve(count);
    for (int v = 0; v < count; ++v) {
      const CVector3f point = areaTransform * verts[indices[v]];
      points.push_back({point.GetX(), point.GetY(), point.GetZ()});
    }
    cursor += ((count + 3) & ~3) / 4;
  };
  if (surfColor.GetAlpha() > 0.f) {
    const auto color = rgba(surfColor);
    batch.SetColor(color);
    const int* cursor = mSurfOffset + 1;
    for (int i = 0; i < numSurfaces; ++i) {
      Primitive primitive;
      primitiveFor(static_cast<uint>(*cursor++), primitive);
      const int count = *cursor++;
      readPoints(cursor, count);
      batch.AppendPolygon(primitive, points, color);
    }
  }
  if (lineColor.GetAlpha() > 0.f) {
    const bool thick = lineWidth > 1.f;
    const auto color = rgba(lineColor.WithAlphaModulatedBy(thick ? 0.5f : 1.f));
    for (int pass = 0; pass < (thick ? 2 : 1); ++pass) {
      if (thick) { batch.SetLineWidth(lineWidth - pass); }
      batch.SetColor(color);
      const int* cursor = mOutlineOffset + 1;
      for (int i = 0; i < numOutlines; ++i) {
        const int count = *cursor++;
        readPoints(cursor, count);
        batch.AppendOutline(points, color);
      }
    }
  }
  return true;
}
#endif

void CMapArea::CMapAreaSurface::SetupGXMaterial() {
  const GXVtxDescList list[2] = {
      {GX_VA_POS, GX_INDEX8},
      {GX_VA_NULL, GX_NONE},
  };
  CGX::SetVtxDescv(list);
  CGX::SetNumChans(1);
  CGX::SetNumTexGens(0);
  CGX::SetNumTevStages(1);
  CGX::SetChanCtrl(CGX::Channel0, false, GX_SRC_REG, GX_SRC_VTX, GX_LIGHT_NULL, GX_DF_NONE,
                   GX_AF_NONE);
  CGX::SetTevColorIn(GX_TEVSTAGE0, GX_CC_ZERO, GX_CC_ZERO, GX_CC_ZERO, GX_CC_KONST);
  CGX::SetTevAlphaIn(GX_TEVSTAGE0, GX_CA_ZERO, GX_CA_ZERO, GX_CA_ZERO, GX_CA_KONST);
  CGX::SetTevColorOp(GX_TEVSTAGE0, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, true, GX_TEVPREV);
  CGX::SetTevAlphaOp(GX_TEVSTAGE0, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, true, GX_TEVPREV);
  CGX::SetTevKColorSel(GX_TEVSTAGE0, GX_TEV_KCSEL_K0);
  CGX::SetTevKAlphaSel(GX_TEVSTAGE0, GX_TEV_KASEL_K0_A);
}

static GXVtxDescList sLitVtxDescList[3] = {
    {GX_VA_POS, GX_INDEX8},
    {GX_VA_NRM, GX_INDEX8},
    {GX_VA_NULL, GX_NONE},
};

static void SetupLitGXMaterial() {
  CGX::SetVtxDescv(sLitVtxDescList);
  CGX::SetNumChans(1);
  CGX::SetNumTexGens(0);
  CGX::SetNumTevStages(1);
  CGX::SetTevColorIn(GX_TEVSTAGE0, GX_CC_ZERO, GX_CC_RASC, GX_CC_KONST, GX_CC_ZERO);
  CGX::SetTevAlphaIn(GX_TEVSTAGE0, GX_CA_ZERO, GX_CA_ZERO, GX_CA_ZERO, GX_CA_KONST);
  CGX::SetStandardTevColorAlphaOp(GX_TEVSTAGE0);
  CGX::SetTevKColorSel(GX_TEVSTAGE0, GX_TEV_KCSEL_K0);
  CGX::SetTevKAlphaSel(GX_TEVSTAGE0, GX_TEV_KASEL_K0_A);
}

static void SetupOutlineGXMaterial() {
  const GXVtxDescList list[2] = {
      {GX_VA_POS, GX_INDEX8},
      {GX_VA_NULL, GX_NONE},
  };
  CGX::SetVtxDescv(list);
  CGX::SetNumChans(1);
  CGX::SetNumTexGens(0);
  CGX::SetNumTevStages(1);
  CGX::SetChanCtrl(CGX::Channel0, false, GX_SRC_REG, GX_SRC_VTX, GX_LIGHT_NULL, GX_DF_NONE,
                   GX_AF_NONE);
  CGX::SetTevColorIn(GX_TEVSTAGE0, GX_CC_ZERO, GX_CC_ZERO, GX_CC_ZERO, GX_CC_KONST);
  CGX::SetTevAlphaIn(GX_TEVSTAGE0, GX_CA_ZERO, GX_CA_ZERO, GX_CA_ZERO, GX_CA_KONST);
  CGX::SetTevColorOp(GX_TEVSTAGE0, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, true, GX_TEVPREV);
  CGX::SetTevAlphaOp(GX_TEVSTAGE0, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, true, GX_TEVPREV);
  CGX::SetTevKColorSel(GX_TEVSTAGE0, GX_TEV_KCSEL_K0);
  CGX::SetTevKAlphaSel(GX_TEVSTAGE0, GX_TEV_KASEL_K0_A);
}

CTransform4f CMapArea::GetAreaPostTransform(const IWorld& world, int aid) {
  return CTransform4f::Translate(mMapAdjustment) * world.IGetAreaAlways(TAreaId(aid))->IGetTM();
}

const CVector3f& CMapArea::GetAreaPostTranslate(const IWorld& world) {
  return mMapAdjustment;
}

void CMapArea::SetupLighting(const CTransform4f& viewXf) {
  CGraphics::SetModelMatrix(CTransform4f::Identity());
  CGraphics::SetUseNormalMatrix(false);
  CTransform4f oldView = CGraphics::GetViewMatrix();
  CGraphics::SetViewPointMatrix(viewXf);
  CGraphics::DisableAllLights();
  CColor lightColor(gpTweakAutoMapper->GetMapSurfaceNormColorLinear(), gpTweakAutoMapper->GetMapSurfaceNormColorLinear(),
                    gpTweakAutoMapper->GetMapSurfaceNormColorLinear(), 1.f);
  CLight light = CLight::BuildDirectional(viewXf.GetForward(), lightColor);
  CGraphics::LoadLight(kLight0, light);
  CGraphics::SetAmbientColor(CColor(gpTweakAutoMapper->GetMapSurfaceNormColorConstant(),
                                    gpTweakAutoMapper->GetMapSurfaceNormColorConstant(),
                                    gpTweakAutoMapper->GetMapSurfaceNormColorConstant(), 1.f));
  PSMTXCopy(CGraphics::GetCameraMtx(), sViewMtx);
  CGraphics::SetViewPointMatrix(oldView);
  CGraphics::SetUseNormalMatrix(true);
}

static GXVtxDescList sOutlineVtxDescList[2] = {
    {GX_VA_POS, GX_INDEX8},
    {GX_VA_NULL, GX_NONE},
};

void CMapArea::Draw(const CColor& surfColor, const CColor& outlineColor,
                           const CTransform4f& areaXf, const CTransform4f& modelXf, int curArea,
                           const CMapWorldInfo& mwInfo, float alpha) const {
  SetupLitGXMaterial();
  CGraphics::SetAlphaCompare(kAF_Always, 0, kAO_Or, kAF_Always, 0);
  CGX::SetTevOrder(GX_TEVSTAGE0, GX_TEXCOORD_NULL, GX_TEXMAP_NULL, GX_COLOR0A0);
  CGX::SetTevOrder(GX_TEVSTAGE1, GX_TEXCOORD_NULL, GX_TEXMAP_NULL, GX_COLOR_NULL);
#ifdef TARGET_PC
  // The vertices are host-order (PostConstruct), the normals big-endian (written by
  // CMemoryStreamOut); both need their real size or Aurora uploads nothing.
  CGX::SetArrayNative(GX_VA_POS, mVertexStart, mVertexCount * sizeof(CVector3f),
                      sizeof(CVector3f));
  CGX::SetArray(GX_VA_NRM, mSurfaceNormals, mSurfaceCount * sizeof(CVector3f), sizeof(CVector3f));
#else
  CGX::SetArray(GX_VA_POS, mVertexStart, sizeof(CVector3f));
  CGX::SetArray(GX_VA_NRM, mSurfaceNormals, sizeof(CVector3f));
#endif
  CGX::SetTevKColor(GX_KCOLOR0, surfColor.GetGXColor());

  CGraphics::SetUseNormalMatrix(false);
  Mtx modelView;
  PSMTXConcat(sViewMtx, areaXf.GetCStyleMatrix(), modelView);
  Mtx normalMtx;
  PSMTXInvXpose(modelView, normalMtx);
  CGX::LoadNrmMtxImm(normalMtx, GX_PNMTX0);
  CGraphics::SetModelMatrix(modelXf * areaXf);
  CGraphics::EnableLight(kLight0);
  CGX::CallDisplayList(mSurfaceDisplayList, mSurfaceDisplayListSize);
  CGraphics::SetUseNormalMatrix(true);
  CGraphics::DisableAllLights();

  CGX::SetVtxDescv(sOutlineVtxDescList);
  CGX::SetTevKColor(GX_KCOLOR0, outlineColor.GetGXColor());
  CGX::SetChanCtrl(CGX::Channel0, false, GX_SRC_REG, GX_SRC_VTX, GX_LIGHT_NULL, GX_DF_NONE,
                   GX_AF_NONE);
  SetupOutlineGXMaterial();
  CGX::CallDisplayList(mOutlineDisplayList, mOutlineDisplayListSize);

  CGraphics::SetModelMatrix(modelXf);
  int doorOffset = 0;
  for (int i = 0; i < mMappableObjCount; ++i) {
    const CMappableObject& obj = mMoStart[i];
    if (CMappableObject::IsDoorType(obj.GetType())) {
#ifdef TARGET_PC
      // Big-endian, like the normals (BuildDisplayLists writes them through CMemoryStreamOut).
      CGX::SetArray(GX_VA_POS, mDoorVertices + doorOffset, 8 * sizeof(CVector3f),
                    sizeof(CVector3f));
#else
      CGX::SetArray(GX_VA_POS, mDoorVertices + doorOffset, sizeof(CVector3f));
#endif
      obj.DrawDoor(curArea, mwInfo, alpha);
      doorOffset += 8 * sizeof(CVector3f);
    }
  }
}

static CAssetId gHackAssetId = kInvalidAssetId;

CFactoryFnReturn FMapAreaFactory(const SObjectTag& objTag, CInputStream& in,
                                       const CVParamTransfer&) {
  gHackAssetId = objTag.GetId();
#ifdef TARGET_PC
  sPortLoadingMapArea = objTag.GetId();
#endif
  return rs_new CMapArea(in, gpResourceFactory->ResourceSize(objTag));
}
