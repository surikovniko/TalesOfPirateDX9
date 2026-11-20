//
#include "stdafx.h"


#include "lwRenderImp.h"
#include "lwDeviceObject.h"
#include "lwResourceMgr.h"
#include "lwShaderMgr.h"
#include "lwD3D.h"
#include "lwxRenderCtrlVS.h"

LW_BEGIN

//
////////////////////////////
// lwRenderCtrlAgent
LW_STD_IMPLEMENTATION(lwRenderCtrlAgent)

lwRenderCtrlAgent::lwRenderCtrlAgent(lwIResourceMgr* res_mgr)
: _res_mgr(res_mgr), _mesh_agent(0), _mtltex_agent(0), _anim_agent(0),
  _render_ctrl(0), _decl_type(VDT_INVALID), _vs_type(VST_INVALID)
{
    lwMatrix44Identity(&_mat_local);
    lwMatrix44Identity(&_mat_parent);
    lwMatrix44Identity(&_mat_global);
}
lwRenderCtrlAgent::~lwRenderCtrlAgent()
{
    LW_IF_RELEASE(_render_ctrl);
}


void lwRenderCtrlAgent::SetLocalMatrix(const lwMatrix44* mat_local)
{
    _mat_local = *mat_local;
    lwMatrix44Multiply(&_mat_global, &_mat_local, &_mat_parent);
}

void lwRenderCtrlAgent::SetParentMatrix(const lwMatrix44* mat_parent)
{
    _mat_parent = *mat_parent;
    lwMatrix44Multiply(&_mat_global, &_mat_local, &_mat_parent);
}
LW_RESULT lwRenderCtrlAgent::SetRenderCtrl(DWORD ctrl_type)
{
    LW_RESULT ret = LW_RET_FAILED;

    LW_IF_RELEASE(_render_ctrl);

    if(LW_FAILED(_res_mgr->CreateRenderCtrlVS(&_render_ctrl, ctrl_type)))
        goto __ret;

    if(LW_FAILED(_render_ctrl->Initialize(this)))
        goto __ret;

    ret = LW_RET_OK;
__ret:
    return ret;
}

LW_RESULT lwRenderCtrlAgent::Clone(lwIRenderCtrlAgent** ret_obj)
{
    LW_RESULT ret = LW_RET_FAILED;

    lwIRenderCtrlAgent* o;

    if(LW_FAILED(_res_mgr->CreateRenderCtrlAgent(&o)))
        goto __ret;

    o->SetRenderCtrl(_render_ctrl->GetType());

    o->SetLocalMatrix(&_mat_local);
    o->SetParentMatrix(&_mat_parent);
    o->SetVertexDeclaration(_decl_type);
    o->SetVertexShader(_vs_type);

    *ret_obj = o;

    ret = LW_RET_OK;
__ret:   
    return ret;
}
LW_RESULT lwRenderCtrlAgent::BeginSet()
{
    LW_RESULT ret = LW_RET_FAILED;

    if(_mesh_agent == NULL || _render_ctrl == NULL)
        goto __ret;

    if(LW_FAILED(_mesh_agent->BeginSet()))
        goto __ret;

    if(LW_FAILED(_render_ctrl->BeginSet(this)))
        goto __ret;

    ret = LW_RET_OK;
__ret:
    return ret;
}
LW_RESULT lwRenderCtrlAgent::EndSet()
{
     LW_RESULT ret = LW_RET_FAILED;

     if(_mesh_agent == NULL || _render_ctrl == NULL)
         goto __ret;

     if(LW_FAILED(_mesh_agent->EndSet()))
         goto __ret;

     if(LW_FAILED(_render_ctrl->EndSet(this)))
         goto __ret;

     ret = LW_RET_OK;
__ret:
     return ret;
}
LW_RESULT lwRenderCtrlAgent::BeginSetSubset(DWORD subset)
{
    LW_RESULT ret = LW_RET_FAILED;

    if(_mtltex_agent == 0 || _render_ctrl == 0)
        goto __ret;

    if(LW_FAILED(_mtltex_agent->BeginSet()))
        goto __ret;


    if(LW_FAILED(_render_ctrl->BeginSetSubset(subset, this)))
        goto __ret;


    ret = LW_RET_OK;
__ret:
    return ret;
}
LW_RESULT lwRenderCtrlAgent::EndSetSubset(DWORD subset)
{
    LW_RESULT ret = LW_RET_FAILED;

    if(_mtltex_agent == 0 || _render_ctrl == 0)
        goto __ret;

    if(LW_FAILED(_mtltex_agent->EndSet()))
            goto __ret;

    if(LW_FAILED(_render_ctrl->EndSetSubset(subset, this)))
            goto __ret;

    ret = LW_RET_OK;
__ret:
    return ret;
}

static void lwFindDrawBoneCtrl(lwIAnimCtrlAgent* agent, lwIAnimCtrlObjBone** obj_bone, lwIAnimCtrlBone** skel)
{
    *obj_bone = 0;
    *skel = 0;
    if(agent == 0)
        return;

    DWORD animobj_num = agent->GetAnimCtrlObjNum();
    for(DWORD i = 0; i < animobj_num; i++)
    {
        lwIAnimCtrlObj* animctrl_obj = agent->GetAnimCtrlObj(i);
        if(animctrl_obj == 0)
            continue;

        lwAnimCtrlObjTypeInfo type_info;
        animctrl_obj->GetTypeInfo(&type_info);
        if(type_info.type != ANIM_CTRL_TYPE_BONE)
            continue;

        *obj_bone = (lwIAnimCtrlObjBone*)animctrl_obj;
        *skel = (lwIAnimCtrlBone*)(*obj_bone)->GetAnimCtrl();
        return;
    }
}

LW_RESULT lwRenderCtrlAgent::DrawSubset(DWORD subset)
{
    LW_RESULT ret = LW_RET_FAILED;

    if(_mesh_agent == NULL)
        goto __ret;

    {
        lwMesh* mesh = (lwMesh*)_mesh_agent->GetMesh();
        if(mesh == 0)
            goto __ret;

        DWORD bucket_num = mesh->GetSubsetBoneBucketNum(subset);
        if(bucket_num == 0)
        {
            if(mesh->HasBoneBuckets())
            {
                lwIAnimCtrlObjBone* obj_bone = 0;
                lwIAnimCtrlBone* skel = 0;
                lwFindDrawBoneCtrl(_anim_agent, &obj_bone, &skel);
                if(LW_FAILED(mesh->BindStream()))
                    goto __ret;
                if(obj_bone && obj_bone->GetBoneRTMSeq())
                {
                    DWORD bone_num = obj_bone->GetBoneRTTMNum();
                    if(bone_num > LW_MAX_BONE_NUM)
                        bone_num = LW_MAX_BONE_NUM;
                    lwUploadBonePalette(_res_mgr->GetDeviceObject(), obj_bone->GetBoneRTMSeq(), bone_num);
                }
            }

            if(LW_FAILED(_mesh_agent->DrawSubset(subset)))
                goto __ret;
        }
        else
        {
            lwIAnimCtrlObjBone* obj_bone = 0;
            lwIAnimCtrlBone* skel = 0;
            lwFindDrawBoneCtrl(_anim_agent, &obj_bone, &skel);

            const lwMatrix44* skel_mat = (skel != 0) ? skel->GetBoneRTMSeq() : 0;
            DWORD skel_num = (skel != 0) ? skel->GetBoneNum() : 0;
            lwIDeviceObject* dev_obj = _res_mgr->GetDeviceObject();

            for(DWORD i = 0; i < bucket_num; i++)
            {
                const lwBoneDrawBucket* bucket = mesh->GetSubsetBoneBucket(subset, i);
                if(bucket == 0)
                    continue;

                lwMatrix44 local[LW_MAX_BONE_NUM];
                DWORD bone_num = bucket->bone_num;
                if(bone_num > LW_MAX_BONE_NUM)
                    bone_num = LW_MAX_BONE_NUM;

                for(DWORD b = 0; b < bone_num; b++)
                {
                    DWORD bone_id = bucket->bone_id[b];
                    if(skel_mat && bone_id < skel_num)
                        local[b] = skel_mat[bone_id];
                    else
                        lwMatrix44Identity(&local[b]);
                }

                lwUploadBonePalette(dev_obj, local, bone_num);
                if(LW_FAILED(mesh->DrawBoneBucket(bucket)))
                    goto __ret;
            }

            if(LW_FAILED(mesh->BindStream()))
                goto __ret;
        }
    }

    ret = LW_RET_OK;
__ret:
    return ret;
}



LW_END
