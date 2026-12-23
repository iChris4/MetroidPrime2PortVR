// SPDX-License-Identifier: GPL-3.0-or-later
#include "port_offhand_repair.h"
#include "port_offhand_plug.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <map>
#include <mutex>
#include <set>
#include <stdexcept>
namespace PortOffhandRepair {
namespace {
using Bytes = std::vector< uint8_t >;
using Key = std::array< int64_t, 3 >;
struct Vec {
  double x, y, z;
};
uint32_t U32(const Bytes& d, size_t p) {
  if (p > d.size() || d.size() - p < 4)
    throw std::runtime_error("arm bounds");
  return uint32_t(d[p]) << 24 | uint32_t(d[p + 1]) << 16 | uint32_t(d[p + 2]) << 8 | d[p + 3];
}
uint16_t U16(const Bytes& d, size_t p) {
  if (p > d.size() || d.size() - p < 2)
    throw std::runtime_error("arm index");
  return uint16_t(d[p]) << 8 | d[p + 1];
}
float F32(const Bytes& d, size_t p) {
  auto u = U32(d, p);
  float f;
  std::memcpy(&f, &u, 4);
  return f;
}
void Put32(Bytes& d, size_t p, uint32_t u) {
  if (p > d.size() || d.size() - p < 4)
    throw std::runtime_error("arm output");
  for (unsigned i = 0; i < 4; ++i)
    d[p + i] = uint8_t(u >> (24 - 8 * i));
}
uint64_t Hash(const Bytes& d) {
  uint64_t h = UINT64_C(14695981039346656037);
  for (auto b : d)
    h = (h ^ b) * UINT64_C(1099511628211);
  return h;
}
const std::map<uint32_t,uint64_t> hashes={
  {0x463d7a4e,UINT64_C(0xd95c4f0e71e3e320)},
  {0xa6b929e6,UINT64_C(0x381d184fcc0d1835)},
  {0x078b71cb,UINT64_C(0x1848b3c777704db7)},
  {0xbacc46c8,UINT64_C(0xb2017d4d4f448b61)}};
struct Corner {
  Bytes bytes;
  Vec p;
  Key key;
  size_t surface;
  uint8_t format;
};
struct Edge {
  unsigned count = 0;
  Corner a, b;
};
struct P2 {
  double x, y;
};
double Cross(P2 a, P2 b, P2 c) { return (b.x - a.x) * (c.y - a.y) - (b.y - a.y) * (c.x - a.x); }
bool Triangulate(const std::vector< Corner >& loop,
                 std::vector< std::array< size_t, 3 > >& triangles) {
  Vec normal{};
  for (size_t i = 0; i < loop.size(); ++i) {
    auto a = loop[i].p, b = loop[(i + 1) % loop.size()].p;
    normal.x += (a.y - b.y) * (a.z + b.z);
    normal.y += (a.z - b.z) * (a.x + b.x);
    normal.z += (a.x - b.x) * (a.y + b.y);
  }
  int axis = 0;
  if (std::abs(normal.y) > std::abs(normal.x))
    axis = 1;
  if (std::abs(normal.z) > (axis == 0 ? std::abs(normal.x) : std::abs(normal.y)))
    axis = 2;
  std::vector< P2 > projected;
  for (auto& c : loop)
    projected.push_back(axis == 0   ? P2{c.p.y, c.p.z}
                        : axis == 1 ? P2{c.p.x, c.p.z}
                                    : P2{c.p.x, c.p.y});
  double area = 0;
  for (size_t i = 0; i < loop.size(); ++i) {
    auto a = projected[i], b = projected[(i + 1) % loop.size()];
    area += a.x * b.y - a.y * b.x;
  }
  if (std::abs(area) < 1e-12)
    return false;
  const double sign = area > 0 ? 1 : -1;
  std::vector< size_t > remaining;
  for (size_t i = 0; i < loop.size(); ++i)
    remaining.push_back(i);
  while (remaining.size() > 3) {
    bool found = false;
    for (size_t i = 0; i < remaining.size(); ++i) {
      size_t a = remaining[(i + remaining.size() - 1) % remaining.size()], b = remaining[i],
             c = remaining[(i + 1) % remaining.size()];
      if (sign * Cross(projected[a], projected[b], projected[c]) <= 1e-12)
        continue;
      bool inside = false;
      for (auto p : remaining)
        if (p != a && p != b && p != c &&
            sign * Cross(projected[a], projected[b], projected[p]) >= -1e-12 &&
            sign * Cross(projected[b], projected[c], projected[p]) >= -1e-12 &&
            sign * Cross(projected[c], projected[a], projected[p]) >= -1e-12) {
          inside = true;
          break;
        }
      if (inside)
        continue;
      triangles.push_back({a, b, c});
      remaining.erase(remaining.begin() + i);
      found = true;
      break;
    }
    if (!found)
      return false;
  }
  triangles.push_back({remaining[0], remaining[1], remaining[2]});
  return true;
}
std::mutex mutex;
std::map< uint32_t, Result > cache;
} // namespace
bool PatchElbowBoundaries(const Bytes& model, Result& out, bool bridgeWrist, const Bytes* skin) {
  out = {};
  try {
    const size_t count = U32(model, 36), materials = U32(model, 40);
    if (count < 6 || count > 1024 || (materials < 1 || materials > 4) || U32(model, 8) != 5)
      return false;
    size_t offset = (44 + count * 4 + 31) & ~size_t(31);
    std::vector< Bytes > sections;
    for (size_t i = 0; i < count; ++i) {
      size_t len = U32(model, 44 + i * 4);
      if (offset > model.size() || len > model.size() - offset)
        return false;
      sections.emplace_back(model.begin() + offset, model.begin() + offset + len);
      offset += len;
    }
    const size_t si = materials + 5, ns = U32(sections.at(si), 0);
    if (ns == 0 || si + 1 + ns != count)
      return false;
    const auto& mat = sections[0];
    size_t mp = 4 + U32(mat, 0) * 4;
    const size_t nm = U32(mat, mp);
    mp += 4;
    const size_t ends = mp;
    mp += nm * 4;
    if (nm == 0 || nm > 256)
      return false;
    std::vector< uint32_t > descs;
    for (size_t i = 0; i < nm; ++i) {
      size_t start = mp + (i ? U32(mat, ends + (i - 1) * 4) : 0);
      descs.push_back(U32(mat, start + 8 + U32(mat, start + 4) * 4));
    }
    const bool lightGlove = bridgeWrist && Hash(model) == hashes.at(0xbacc46c8);
    std::map< std::pair< Key, Key >, Edge > edges;
    std::vector< std::array< Corner, 3 > > originalTriangles;
    std::vector< size_t > used(ns), starts(ns), strides(ns);
    for (size_t surf = 0; surf < ns; ++surf) {
      const auto& data = sections[si + 1 + surf];
      const size_t mi = U32(data, 12);
      if (mi >= descs.size())
        return false;
      uint32_t desc = descs[mi];
      size_t stride = 0, width = 0;
      for (unsigned i = 0; i < 11; ++i) {
        unsigned type = (desc >> (2 * i)) & 3;
        if (type == 1)
          return false;
        size_t w = type == 0 ? 0 : type == 2 ? 1 : 2;
        if (i == 0)
          width = w;
        stride += w;
      }
      if (width == 0 || stride == 0)
        return false;
      starts[surf] = ((U32(model,4)>=4 ? 0x4f:0x4b) + U32(data, 28)) & ~size_t(31);
      size_t matrixBytes=0;
      for(unsigned bit=24;bit<32;++bit)matrixBytes+=(desc>>bit)&1u;
      stride+=matrixBytes;
      strides[surf] = stride;
      size_t at = starts[surf], len = U32(data, 16) & 0x7fffffff;
      if (at > data.size() || len > data.size() - at)
        return false;
      const size_t end = at + len;
      while (at < end && data[at]) {
        if (end - at < 3)
          return false;
        const uint8_t op = data[at++];
        const size_t nv = U16(data, at);
        at += 2;
        if (nv > (end - at) / stride)
          return false;
        std::vector< Corner > corners;
        for (size_t i = 0; i < nv; ++i) {
          const size_t v = width == 1 ? data[at+matrixBytes] : U16(data, at+matrixBytes);
          const size_t p = v * 12;
          Vec pos{F32(sections[materials], p), F32(sections[materials], p + 4),
                  F32(sections[materials], p + 8)};
          if (!std::isfinite(pos.x) || !std::isfinite(pos.y) || !std::isfinite(pos.z) ||
              std::abs(pos.x) > 10000 || std::abs(pos.y) > 10000 || std::abs(pos.z) > 10000)
            return false;
          Key key{std::llround(pos.x * 100000), std::llround(pos.y * 100000),
                  std::llround(pos.z * 100000)};
          corners.push_back({Bytes(data.begin() + at, data.begin() + at + stride), pos, key, surf,
                             uint8_t(op & 7)});
          // Light Suit glove rim, including normal/UV splits. Bank 1
          // uses slot 4 for the elbow and slot 3 for the wrist.
          const bool gloveRim = (v >= 257 && v <= 278) || (v >= 283 && v <= 302) ||
                                (v >= 311 && v <= 319);
          if (lightGlove && gloveRim && matrixBytes == 2 &&
              U16(data,44) == 1 && data[at] == 12 && data[at+1] == 12) {
            corners.back().bytes[0] = corners.back().bytes[1] = 9;
          }
          at += stride;
        }
        const auto triangle = [&](size_t a, size_t b, size_t c) {
          if (corners[a].key == corners[b].key || corners[b].key == corners[c].key ||
              corners[a].key == corners[c].key)
            return;
          originalTriangles.push_back({corners[a], corners[b], corners[c]});
        };
        switch (op & 0xf8) {
        case 0x90:
          if (nv % 3)
            return false;
          for (size_t i = 0; i < nv; i += 3)
            triangle(i, i + 1, i + 2);
          break;
        case 0x98:
          for (size_t i = 0; i + 2 < nv; ++i)
            triangle(i + (i & 1), i + 1 - (i & 1), i + 2);
          break;
        case 0xa0:
          for (size_t i = 1; i + 1 < nv; ++i)
            triangle(0, i, i + 1);
          break;
        case 0x80:
          if (nv % 4)
            return false;
          for (size_t i = 0; i < nv; i += 4) {
            triangle(i, i + 1, i + 2);
            triangle(i, i + 2, i + 3);
          }
          break;
        default:
          return false;
        }
      }
      used[surf] = at;
    }
    for (auto& tri : originalTriangles)
      for (unsigned i = 0; i < 3; ++i) {
        auto& x = tri[i];
        auto& y = tri[(i + 1) % 3];
        auto& edge = edges[std::minmax(x.key, y.key)];
        if (edge.count++ == 0) {
          edge.a = x;
          edge.b = y;
        }
      }
    std::map< Key, std::vector< Key > > adjacent;
    std::map< Key, Corner > vertices;
    for (const auto& [key, edge] : edges)
      if (edge.count == 1) {
        adjacent[edge.a.key].push_back(edge.b.key);
        adjacent[edge.b.key].push_back(edge.a.key);
        vertices.emplace(edge.a.key, edge.a);
        vertices.emplace(edge.b.key, edge.b);
      }
    std::set< Key > seen;
    std::vector< Bytes > patches(ns);
    const auto emit = [&](size_t surf, const Corner& a, const Corner& b, const Corner& c) {
      auto& bytes = patches[surf];
      bytes.push_back(uint8_t(0x90 | a.format));
      bytes.push_back(0);
      bytes.push_back(3);
      for (const auto* v : {&a, &b, &c})
        bytes.insert(bytes.end(), v->bytes.begin(), v->bytes.end());
    };
    for (auto& tri : originalTriangles)
      emit(tri[0].surface, tri[0], tri[1], tri[2]);
    // Open only the hidden end caps, then join their actual boundary edges.
    // Keep all existing vertex positions, skin weights, and fingers unchanged.
    std::vector<int> banks;
    if (bridgeWrist && skin) {
      std::vector<uint32_t> rigidBone;
      size_t sp = 4;
      for (size_t i=0; i<U32(*skin,0); ++i) {
        size_t influences=U32(*skin,sp);
        rigidBone.push_back(influences==1 ? U32(*skin,sp+4) : ~0u);
        sp += 4 + influences*8 + 4;
      }
      const size_t nb=U32(*skin,sp); sp+=4;
      for(size_t i=0;i<nb;++i,sp+=2) banks.push_back(int16_t(U16(*skin,sp)));
      const auto group = [&](const Corner& c) {
        return banks.at(size_t(U16(sections[si+1+c.surface],44))*10+c.bytes.at(0)/3);
      };
      std::map<Key,std::vector<Key>> graph;
      std::map<Key,Corner> all;
      for(const auto& t:originalTriangles) for(size_t i=0;i<3;++i) {
        all.emplace(t[i].key,t[i]);
        graph[t[i].key].push_back(t[(i+1)%3].key);
        graph[t[(i+1)%3].key].push_back(t[i].key);
      }
      std::set<Key> visited;
      std::vector<Corner> fore,hand;
      std::vector<std::array<Corner,3>> backing;
      for(const auto& [start,c]:all) {
        if(visited.count(start))continue;
        std::set<Key> component;
        std::vector<Key> todo{start};
        double low=c.p.y,high=low;
        while(!todo.empty()) {
          const auto k=todo.back();todo.pop_back();
          if(!visited.insert(k).second)continue;
          component.insert(k);low=std::min(low,all.at(k).p.y);high=std::max(high,all.at(k).p.y);
          for(const auto& next:graph[k])if(!visited.count(next))todo.push_back(next);
        }
        const bool isFore=low<0 && high>.25 && high<.31;
        const bool isHand=low>.25 && high>.4;
        if(!isFore && !isHand)continue;
        // Only remove the central disk inside the raised lip. Varia's
        // glove already has an open socket. Dark has a triangulated cap.
        const bool dark = Hash(model)==hashes.at(0x078b71cb);
        if (dark && isHand) {
          // Dark uses the same skeleton as Varia, but splits some knuckle
          // rings between adjacent bones. Resolve each corner in its own
          // matrix bank, including duplicates along material seams.
          for (auto& tri : originalTriangles) for (auto& v : tri) {
            if (!component.count(v.key)) continue;
            const auto bone = rigidBone.at(group(v));
            auto target = bone;
            if (bone == 3) target = 4; // glove side of the wrist socket
            // Match the proximal and middle rings to Varia's assignments.
            else if (bone == 13 && v.p.y < .425) target = 8;
            else if (bone == 18 && v.p.y < .45) target = 13;
            else if (bone == 16 && v.p.y < .43) target = 11;
            else if (bone == 21 && v.p.y < .46) target = 16;
            if (target == bone) continue;
            const size_t base = size_t(U16(sections[si+1+v.surface],44))*10;
            size_t slot = 0;
            for (; slot < 10; ++slot) {
              const int index = banks.at(base+slot);
              if (index >= 0 && rigidBone.at(index) == target) break;
            }
            if (slot == 10) throw std::runtime_error("missing glove bone");
            v.bytes[0] = v.bytes[1] = uint8_t(slot*3);
          }
        }
        std::vector<std::array<Corner,3>> retained;
        for(const auto& t:originalTriangles) {
          const bool cap=component.count(t[0].key) && (isFore ?
              std::any_of(t.begin(),t.end(),[](const Corner& v){
                return v.p.y>.26 && v.p.y<.28 && std::abs(v.p.x)<.011 && std::abs(v.p.z)<.003;
              }) : dark && std::all_of(t.begin(),t.end(),[](const Corner& v){
                return v.p.y<.2715 && v.p.x>-.031 && v.p.x<.017 && std::abs(v.p.z)<.032;
              }) && std::any_of(t.begin(),t.end(),[](const Corner& v){
                return (v.p.x>.014 && v.p.y<.266) || (v.p.x>.006 && v.p.z<-.021 && v.p.y<.265);
              }));
          // Keep the recessed cuff disk as a backing behind the sleeve.
          // It covers the inside when a sharp bend folds the sleeve back.
          if(cap && isFore)backing.push_back(t);
          if(cap)++out.removedTriangles;else retained.push_back(t);
        }
        originalTriangles=std::move(retained);
        // Follow the actual mesh boundary, including its inset corners. A
        // convex hull skips those corners and leaves stretched, open flaps.
        std::map<std::pair<Key,Key>,Edge> rimEdges;
        for(const auto& t:originalTriangles)if(component.count(t[0].key))for(size_t i=0;i<3;++i){
          const auto& a=t[i];const auto& b=t[(i+1)%3];
          auto& e=rimEdges[std::minmax(a.key,b.key)];
          if(e.count++==0){e.a=a;e.b=b;}
        }
        std::map<Key,std::vector<Key>> rimGraph;
        std::map<Key,Corner> rimCorners;
        for(const auto& [key,e]:rimEdges)if(e.count==1 && e.a.p.y>.22 && e.b.p.y>.22){
          rimGraph[e.a.key].push_back(e.b.key);rimGraph[e.b.key].push_back(e.a.key);
          rimCorners.emplace(e.a.key,e.a);rimCorners.emplace(e.b.key,e.b);
        }
        if(rimGraph.empty())throw std::runtime_error("missing wrist rim");
        for(const auto& [key,next]:rimGraph)if(next.size()!=2)throw std::runtime_error("open wrist rim");
        std::vector<Corner> hull;
        auto current=rimGraph.begin()->first,previous=current;
        do {
          hull.push_back(rimCorners.at(current));
          const auto& next=rimGraph.at(current);
          const auto following=next[0]==previous?next[1]:next[0];
          previous=current;current=following;
          if(hull.size()>rimGraph.size())throw std::runtime_error("wrist rim cycle");
        }while(current!=hull.front().key);
        if(hull.size()!=rimGraph.size())throw std::runtime_error("multiple wrist rims");
        double area=0;
        for(size_t i=0;i<hull.size();++i){const auto& a=hull[i].p;const auto& b=hull[(i+1)%hull.size()].p;area+=a.x*b.z-a.z*b.x;}
        if(area<0)std::reverse(hull.begin(),hull.end());
        (isFore?fore:hand)=std::move(hull);
      }
      for(auto& patch:patches)patch.clear();
      for(const auto& t:backing)emit(t[0].surface,t[0],t[1],t[2]);
      out.removedTriangles-=backing.size();
      for(const auto& t:originalTriangles)emit(t[0].surface,t[0],t[1],t[2]);
      if(fore.size()>=3 && hand.size()>=3) {
        // Both rings run counterclockwise in X/Z. Match their phase without
        // changing the native rim positions or the skinning of either side.
        size_t phase=0;double best=1e30;
        for(size_t k=0;k<hand.size();++k){double score=0;
          for(size_t i=0;i<fore.size();++i){const auto& a=fore[i].p;const auto& b=hand[(k+i*hand.size()/fore.size())%hand.size()].p;
            score+=(a.x-b.x)*(a.x-b.x)+(a.z-b.z)*(a.z-b.z);}
          if(score<best){best=score;phase=k;}
        }
        std::rotate(hand.begin(),hand.begin()+phase,hand.end());
        // The cuff disk has flat end-facing normals. Use the nearest
        // glove rim normal around the sleeve so its shading runs lengthwise.
        for(auto& f:fore) {
          const auto distance=[&](const Corner& h){
            const double x=f.p.x-h.p.x,z=f.p.z-h.p.z;
            return x*x+z*z;
          };
          const auto h=std::min_element(hand.begin(),hand.end(),[&](const Corner& a,const Corner& b){
            return distance(a)<distance(b);
          });
          f.bytes[4]=h->bytes[4];
          f.bytes[5]=h->bytes[5];
        }
        Corner swatch=hand.front();
        for(const auto& t:originalTriangles)for(const auto& v:t)
          if(v.surface==hand.front().surface && v.p.y>.30 && v.p.y<.345 && v.p.z<swatch.p.z)
            swatch=v;
        const auto connect=[&](Corner a,Corner b,Corner c){
          const std::array<int,3> groups{group(a),group(b),group(c)};
          // The connector belongs to the glove, not the cuff's metal material.
          const auto material=U32(sections[si+1+hand.front().surface],12);
          // Sample a single glove texel across the sleeve to avoid stretching
          // the atlas across the wrist when the hand rolls.
          const auto& texel=swatch.bytes;
          for(auto* v : {&a,&b,&c})std::copy(texel.begin()+6,texel.end(),v->bytes.begin()+6);

          for(size_t surf=0;surf<ns;++surf){
            if(U32(sections[si+1+surf],12)!=material)continue;
            if(strides[surf]!=a.bytes.size() || a.bytes.size()!=b.bytes.size() || a.bytes.size()!=c.bytes.size())continue;
            const size_t base=size_t(U16(sections[si+1+surf],44))*10;
            std::array<size_t,3> slots{};bool found=true;
            for(size_t v=0;v<3;++v){size_t j=0;while(j<10 && banks.at(base+j)!=groups[v])++j;slots[v]=j;found &= j<10;}
            if(!found)continue;
            Corner* vertices[]={&a,&b,&c};
            for(size_t v=0;v<3;++v){vertices[v]->bytes[0]=vertices[v]->bytes[1]=uint8_t(slots[v]*3);vertices[v]->format=a.format;}
            emit(surf,a,b,c);++out.triangles;return;
          }
          throw std::runtime_error("wrist connector palette");
        };
        size_t i=0,j=0;
        while(i<fore.size() || j<hand.size()) {
          if(i<fore.size() && (j==hand.size() || double(i+1)/fore.size()<double(j+1)/hand.size())){
            connect(fore[i%fore.size()],hand[j%hand.size()],fore[(i+1)%fore.size()]);++i;
          }else{connect(fore[i%fore.size()],hand[j%hand.size()],hand[(j+1)%hand.size()]);++j;}
        }
        ++out.wristBridges;
      }
    }
    std::vector< std::vector< Corner > > wristRings;
    for (const auto& [start, neighbors] : adjacent) {
      if (seen.count(start))
        continue;
      std::vector< Key > component, todo{start};
      bool closed = true;
      while (!todo.empty()) {
        Key k = todo.back();
        todo.pop_back();
        if (!seen.insert(k).second)
          continue;
        component.push_back(k);
        if (adjacent[k].size() != 2)
          closed = false;
        for (auto& next : adjacent[k])
          if (!seen.count(next))
            todo.push_back(next);
      }
      if (!closed || component.size() < 3 || component.size() > 64)
        continue;
      const auto& first = edges.at(std::minmax(start, neighbors[0]));
      Key a = first.a.key, b = first.b.key;
      std::vector< Corner > loop{vertices.at(a)};
      Key previous = a, current = b;
      while (current != a && loop.size() <= component.size()) {
        loop.push_back(vertices.at(current));
        const auto& next = adjacent.at(current);
        Key following = next[0] == previous ? next[1] : next[0];
        previous = current;
        current = following;
      }
      if (current != a || loop.size() != component.size())
        continue;
      const bool atWrist =
          std::all_of(loop.begin(), loop.end(), [](auto& c) { return c.p.y > .25 && c.p.y < .31; });
      double lowX = loop[0].p.x, highX = lowX, lowZ = loop[0].p.z, highZ = lowZ;
      for (auto& c : loop) {
        lowX = std::min(lowX, c.p.x);
        highX = std::max(highX, c.p.x);
        lowZ = std::min(lowZ, c.p.z);
        highZ = std::max(highZ, c.p.z);
      }
      if (bridgeWrist && atWrist && highX - lowX > .025 && highZ - lowZ > .025) {
        wristRings.push_back(loop);
        continue;
      }
      // Fusion's wrist is already continuous. Keep other finger openings alone;
      // the small retail Power wrist pinhole can use the same weighted corners.
      if (std::any_of(loop.begin(), loop.end(), [](auto& c) { return c.p.y >= .22; }) &&
          !(bridgeWrist && atWrist && loop.size() <= 8))
        continue;
      std::reverse(loop.begin() + 1, loop.end()); // opposite winding to the existing boundary
      std::vector< std::array< size_t, 3 > > triangles;
      if (!Triangulate(loop, triangles))
        continue;
      const size_t surf = first.a.surface;
      if (std::any_of(loop.begin(), loop.end(), [&](auto& c) {
            return c.bytes.size() != strides[surf] || c.format != first.a.format ||
                (U32(model,4)>=4 && U16(sections[si+1+c.surface],44) != U16(sections[si+1+surf],44));
          }))
        continue;
      for (auto& tri : triangles)
        emit(surf, loop[tri[0]], loop[tri[1]], loop[tri[2]]);
      out.triangles += triangles.size();
      ++out.loops;
    }
    if (bridgeWrist && wristRings.size() == 2) {
      auto& a = wristRings[0];
      auto& nativeB = wristRings[1];
      const size_t n = a.size(), m = nativeB.size(), surf = a[0].surface;
      if (std::any_of(nativeB.begin(), nativeB.end(), [&](auto& c) {
            return c.bytes.size() != strides[surf] || c.format != a[0].format ||
                (U32(model,4)>=4 && U16(sections[si+1+c.surface],44) != U16(sections[si+1+surf],44));
          }))
        return false;
      // Reverse the other boundary and choose the phase with the least twist.
      size_t bestStart = 0;
      double best = 1e30;
      for (size_t start = 0; start < m; ++start) {
        double score = 0;
        for (size_t i = 0; i < n; ++i) {
          const auto& p = a[i].p;
          const auto& q = nativeB[(start + m - (i * m / n) % m) % m].p;
          score += (p.x - q.x) * (p.x - q.x) + (p.z - q.z) * (p.z - q.z);
        }
        if (score < best) {
          best = score;
          bestStart = start;
        }
      }
      std::vector< Corner > b;
      for (size_t j = 0; j < m; ++j)
        b.push_back(nativeB[(bestStart + m - j) % m]);
      size_t i = 0, j = 0;
      while (i < n || j < m) {
        if (i < n && (j == m || double(i + 1) / n < double(j + 1) / m)) {
          emit(surf, a[(i + 1) % n], a[i % n], b[j % m]);
          ++i;
        } else {
          emit(surf, a[i % n], b[j % m], b[(j + 1) % m]);
          ++j;
        }
        ++out.triangles;
      }
      ++out.wristBridges;
    }
    if (bridgeWrist) {
      const auto ring = PlugRing(originalTriangles);
      const auto corners = PlugCorners(originalTriangles, ring);
      std::vector< std::array< size_t, 3 > > triangles;
      std::vector< std::pair< size_t, std::array< Corner, 3 > > > plug;
      const auto add = [&](const std::array< size_t, 3 >& t) {
        for (const auto& a : corners[t[0]])
          for (const auto& b : corners[t[1]])
            for (const auto& c : corners[t[2]])
              if (a.surface == b.surface && b.surface == c.surface && a.format == b.format &&
                  b.format == c.format) {
                plug.push_back({a.surface, {a, b, c}});
                return true;
              }
        // The ring runs through surfaces with different bones: move the corners into one that has them.
        for (size_t surf = 0; surf < ns && !banks.empty(); ++surf) {
          const auto bank = [&](size_t s) { return size_t(U16(sections[si + 1 + s], 44)) * 10; };
          const auto desc = [&](size_t s) { return descs[U32(sections[si + 1 + s], 12)]; };
          std::array< Corner, 3 > moved;
          bool found = true;
          for (size_t i = 0; i < 3 && found; ++i) {
            found = false;
            for (const auto& c : corners[t[i]]) {
              const int bone = banks.at(bank(c.surface) + c.bytes.at(0) / 3);
              for (size_t slot = 0; slot < 10 && !found; ++slot)
                if (desc(c.surface) == desc(surf) && banks.at(bank(surf) + slot) == bone) {
                  moved[i] = c;
                  moved[i].bytes[0] = moved[i].bytes[1] = uint8_t(slot * 3);
                  found = i == 0 || c.format == moved[0].format;
                }
              if (found)
                break;
            }
          }
          if (found) {
            plug.push_back({surf, moved});
            return true;
          }
        }
        return false;
      };
      if (ring.size() >= 3 && Triangulate(ring, triangles) &&
          std::all_of(triangles.begin(), triangles.end(), add)) {
        for (const auto& [surf, t] : plug)
          emit(surf, t[0], t[1], t[2]);
        out.plugTriangles = plug.size();
      }
    }
    if (!out.triangles)
      return false;
    size_t cumulative = 0;
    for (size_t i = 0; i < ns; ++i) {
      auto& data = sections[si + 1 + i];
      data.resize(starts[i]);
      data.insert(data.end(), patches[i].begin(), patches[i].end());
      data.resize((data.size() + 31) & ~size_t(31), 0);
      Put32(data, 16, uint32_t(data.size() - starts[i]));
      cumulative += data.size();
      Put32(sections[si], 4 + i * 4, uint32_t(cumulative));
    }
    Bytes rebuilt(model.begin(), model.begin() + ((44 + count * 4 + 31) & ~size_t(31)));
    for (size_t i = 0; i < count; ++i) {
      Put32(rebuilt, 44 + i * 4, uint32_t(sections[i].size()));
      rebuilt.insert(rebuilt.end(), sections[i].begin(), sections[i].end());
    }
    out.model = {0x434d444c, std::move(rebuilt)};
    return true;
  } catch (const std::exception&) {
    out = {};
    return false;
  }
}
bool IsResource(uint32_t id) { return hashes.count(id) != 0; }
bool Build(uint32_t id, const Bytes& model, Result& out) {
  out = {};
  auto it = hashes.find(id);
  return it != hashes.end() && Hash(model) == it->second && PatchElbowBoundaries(model, out, true);
}
const PortCannonRepair::Resource* Find(uint32_t id, const PortCannonRepair::DiscReader& read) {
  if (!IsResource(id))
    return nullptr;
  std::lock_guard< std::mutex > lock(mutex);
  auto it = cache.find(id);
  if (it == cache.end()) {
    Result result;
    Bytes bytes;
    if (read(id, bytes)) {
      Bytes skin;
      const uint32_t skinId=id==0x463d7a4e ? 0x2d12d598 : id==0x078b71cb ? 0x6ca4de1d : 0;
      const uint64_t skinHash=id==0x463d7a4e ? UINT64_C(0xaae5d7e7e414b831) : UINT64_C(0x6a9de5b771ebd5b2);
      if(skinId && Hash(bytes)==hashes.at(id) && read(skinId,skin) && Hash(skin)==skinHash)
        PatchElbowBoundaries(bytes,result,true,&skin);
      else Build(id, bytes, result);
    }
    it = cache.emplace(id, std::move(result)).first;
  }
  return it->second.model.data.empty() ? nullptr : &it->second.model;
}
void Reset() {
  std::lock_guard< std::mutex > lock(mutex);
  cache.clear();
}
} // namespace PortOffhandRepair
