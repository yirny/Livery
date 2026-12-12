// SPDX-License-Identifier: GPL-3.0-or-later
//
// The biped dump; see BipedDump.h. A slot's entry in BipedAnim::objects is what the actor wears
// there now, in bufferedObjects what the last model update attached; partClone is the 3D attached
// for it. A shape's partitions say which body slots its triangles belong to and whether the
// engine shows them.
#include "PCH.h"

#include "BipedDump.h"

#include "Settings.h"

#include <format>
#include <string>

namespace
{
	std::string NameOf(const RE::NiAVObject* a_object)
	{
		return a_object ? std::string{ a_object->name.c_str() } : std::string{ "-" };
	}

	std::string FormText(const RE::TESForm* a_form)
	{
		if (!a_form) {
			return "-";
		}
		auto kind = "form";
		if (a_form->Is(RE::FormType::Armor)) {
			kind = "ARMO";
		} else if (a_form->Is(RE::FormType::Armature)) {
			kind = "ARMA";
		}
		return std::format("{:08X} {}", a_form->GetFormID(), kind);
	}

	void LogSlots(const RE::BIPOBJECT (&a_objects)[RE::BIPED_OBJECTS::kTotal], std::string_view a_array)
	{
		constexpr int kFirstSlot = 30;  // objects[0] is body slot 30
		for (int i = 0; i < RE::BIPED_OBJECTS::kTotal; ++i) {
			const auto& object = a_objects[i];
			if (!object.item && !object.partClone) {
				continue;
			}
			const auto* clone = object.partClone.get();
			logger::info("  {}[{}] item {} addon {} clone {} \"{}\" under \"{}\"", a_array, kFirstSlot + i, FormText(object.item),
				FormText(object.addon), static_cast<const void*>(clone), NameOf(clone), NameOf(clone ? clone->parent : nullptr));
		}
	}

	// The child of the actor's root that holds the object: an armor's attached node.
	const RE::NiAVObject* TopNode(const RE::NiAVObject* a_object, const RE::NiAVObject* a_root)
	{
		const RE::NiAVObject* node = a_object;
		while (node && node->parent && node->parent != a_root) {
			node = node->parent;
		}
		return node;
	}

	void LogShapes(RE::NiAVObject* a_root)
	{
		RE::BSVisit::TraverseScenegraphGeometries(a_root, [a_root](RE::BSGeometry* a_shape) {
			const auto* skin = a_shape->GetGeometryRuntimeData().skinInstance.get();
			const auto* dismember = skin ? netimmerse_cast<const RE::BSDismemberSkinInstance*>(skin) : nullptr;
			if (!dismember) {
				return RE::BSVisit::BSVisitControl::kContinue;
			}
			const auto& data = dismember->GetRuntimeData();
			std::string partitions;
			for (std::int32_t i = 0; i < data.numPartitions && data.partitions; ++i) {
				partitions += std::format(" {}{}", data.partitions[i].slot, data.partitions[i].visible ? "" : "(off)");
			}
			logger::info("  shape {} \"{}\" in \"{}\" {:08X} under \"{}\"{}: partitions{}", static_cast<const void*>(a_shape),
				NameOf(a_shape), NameOf(a_shape->parent), static_cast<std::uint32_t>(a_shape->GetFlags().underlying()),
				NameOf(TopNode(a_shape, a_root)), a_shape->GetAppCulled() ? " culled" : "", partitions);
			return RE::BSVisit::BSVisitControl::kContinue;
		});
	}
}

namespace BipedDump
{
	void Log(RE::Actor& a_actor, std::string_view a_when)
	{
		if (!Settings::DumpBiped()) {
			return;
		}
		const auto& biped = a_actor.GetBiped(false);
		auto*       root = a_actor.Get3D(false);
		logger::info("Biped of {:08X} {}:", a_actor.GetFormID(), a_when);
		if (!biped || !root) {
			logger::info("  no third-person 3D");
			return;
		}
		LogSlots(biped->objects, "objects");
		LogSlots(biped->bufferedObjects, "buffered");
		LogShapes(root);
	}
}
