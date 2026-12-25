// SPDX-License-Identifier: LGPL-2.1-or-later
// Tests exact GLSL source transformed by glslc -> SPIR-V -> SPIRV-Cross -> SM5.
#include <windows.h>
#include <d3d11.h>
#include <d3dcompiler.h>
#include <cstdint>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <vector>
#include <stdexcept>
template<class T>struct P{T*p=nullptr;~P(){if(p)p->Release();}};
static void ck(HRESULT h){if(FAILED(h))throw std::runtime_error("D3D11 failed");}
struct V{uint32_t a,b,high,pad;};
int main(int argc,char**argv)try{
 if(argc!=2)return 2;
 std::ifstream f(argv[1],std::ios::binary);std::vector<char>src((std::istreambuf_iterator<char>(f)),{});
 P<ID3DBlob>blob,err;HRESULT rc=D3DCompile(src.data(),src.size(),argv[1],nullptr,nullptr,"main","cs_5_0",
           D3DCOMPILE_WARNINGS_ARE_ERRORS,0,&blob.p,&err.p);
 if(err.p)fwrite(err.p->GetBufferPointer(),1,err.p->GetBufferSize(),stderr);
 ck(rc);
 P<ID3D11Device>d;P<ID3D11DeviceContext>c;ck(D3D11CreateDevice(nullptr,D3D_DRIVER_TYPE_WARP,nullptr,0,nullptr,0,D3D11_SDK_VERSION,&d.p,nullptr,&c.p));
 P<ID3D11ComputeShader>sh;ck(d.p->CreateComputeShader(blob.p->GetBufferPointer(),blob.p->GetBufferSize(),nullptr,&sh.p));
 std::vector<V>v;uint32_t n[]={0,1,2,0xfffe,0xffff,0x10000,0x10001,0xffff0000,0xffff0001,
    0x7fffffff,0x80000000,0x80000001,0xfffffffe,0xffffffff,0x7fff8000,0x80007fff};
 for(auto a:n)for(auto b:n)for(auto x:n)v.push_back({a,b,x,0});
 uint32_t state=0x7f17d434;auto rand32=[&](){state^=state<<13;state^=state>>17;state^=state<<5;return state;};
 for(int i=0;i<262144;i++)v.push_back({rand32(),rand32(),rand32(),0});
 const unsigned count=v.size(),bytes=count*5*4;
 P<ID3D11Buffer>input,output,read;P<ID3D11ShaderResourceView>srv;P<ID3D11UnorderedAccessView>uav;
 D3D11_BUFFER_DESC i{};i.ByteWidth=count*16;i.Usage=D3D11_USAGE_IMMUTABLE;i.BindFlags=D3D11_BIND_SHADER_RESOURCE;
 i.MiscFlags=D3D11_RESOURCE_MISC_BUFFER_ALLOW_RAW_VIEWS;D3D11_SUBRESOURCE_DATA vals{v.data(),0,0};ck(d.p->CreateBuffer(&i,&vals,&input.p));
 D3D11_SHADER_RESOURCE_VIEW_DESC sd{};sd.Format=DXGI_FORMAT_R32_TYPELESS;sd.ViewDimension=D3D11_SRV_DIMENSION_BUFFEREX;
 sd.BufferEx.NumElements=count*4;sd.BufferEx.Flags=D3D11_BUFFEREX_SRV_FLAG_RAW;ck(d.p->CreateShaderResourceView(input.p,&sd,&srv.p));
 D3D11_BUFFER_DESC o=i;o.ByteWidth=bytes;o.Usage=D3D11_USAGE_DEFAULT;o.BindFlags=D3D11_BIND_UNORDERED_ACCESS;
 ck(d.p->CreateBuffer(&o,nullptr,&output.p));D3D11_UNORDERED_ACCESS_VIEW_DESC ud{};
 ud.Format=DXGI_FORMAT_R32_TYPELESS;ud.ViewDimension=D3D11_UAV_DIMENSION_BUFFER;
 ud.Buffer.NumElements=count*5;ud.Buffer.Flags=D3D11_BUFFER_UAV_FLAG_RAW;ck(d.p->CreateUnorderedAccessView(output.p,&ud,&uav.p));
 o.Usage=D3D11_USAGE_STAGING;o.BindFlags=0;o.MiscFlags=0;o.CPUAccessFlags=D3D11_CPU_ACCESS_READ;ck(d.p->CreateBuffer(&o,nullptr,&read.p));
 c.p->CSSetShader(sh.p,nullptr,0);c.p->CSSetShaderResources(0,1,&srv.p);c.p->CSSetUnorderedAccessViews(1,1,&uav.p,nullptr);
 c.p->Dispatch((count+63)/64,1,1);c.p->ClearState();c.p->CopyResource(read.p,output.p);
 D3D11_MAPPED_SUBRESOURCE m{};ck(c.p->Map(read.p,0,D3D11_MAP_READ,0,&m));
 auto got=(const uint32_t*)m.pData;unsigned mismatches=0;
 for(unsigned j=0;j<count;j++){
    const auto a=v[j].a,b=v[j].b,k=v[j].high;uint64_t u=uint64_t(a)*b;
    int64_t s=int64_t(int32_t(a))*int32_t(b);uint64_t w=(uint64_t(k)<<32|a)*b;
    uint32_t expected[]={uint32_t(u),uint32_t(u>>32),uint32_t(uint64_t(s)>>32),uint32_t(w>>32),uint32_t(u>>20)};
    for(unsigned x=0;x<5;x++)if(got[j*5+x]!=expected[x])mismatches++;
 }
 c.p->Unmap(read.p,0);
 printf("SM5 WARP exact uint/signed/wide/Q20 product vectors=%u compared words=%u mismatches=%u\n",count,count*5,mismatches);
 return mismatches?1:0;
}catch(std::exception const&e){fprintf(stderr,"%s\n",e.what());return 1;}
