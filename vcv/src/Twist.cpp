#include "plugin.hpp"
#include "SharedDSP.h"

/*
Twist — a dual waveform generator in the spirit of the Buchla 259e.

All of the DSP lives in ../../shared, shared with the Daisy firmware.
Everything in this file is VCV front panel: it reads knobs and jacks into
SharedDSP::Controls, scales the outputs to Rack's voltages, and lights lamps.

Layout coordinates come from measurements of the original panel, rescaled to
16 HP, and are generated together with res/Twist.svg by ../../tools/gen_panel.py
so the two cannot drift.
*/

using shared::SharedDSP;

struct Twist : Module {
	enum ParamId {
		PRIN_COARSE_PARAM,
		PRIN_FINE_PARAM,
		PRIN_FM_PARAM,
		PRIN_CV_ATTEN_PARAM,
		MORPH_PARAM,
		MORPH_ATTEN_PARAM,
		WARP_PARAM,
		WARP_ATTEN_PARAM,
		MOD_COARSE_PARAM,
		MOD_FINE_PARAM,
		MOD_FM_PARAM,
		MOD_CV_ATTEN_PARAM,
		MOD_INDEX_PARAM,
		MOD_INDEX_ATTEN_PARAM,
		TIMBRE_GREEN_PARAM,
		TIMBRE_RED_PARAM,
		RANGE_PARAM,
		SHAPE_PARAM,
		MOD_TYPE_PARAM,
		PARAMS_LEN
	};
	enum InputId {
		PRIN_CV_INPUT,
		PRIN_FM_INPUT,
		MORPH_CV_INPUT,
		WARP_CV_INPUT,
		MOD_CV_INPUT,
		MOD_FM_INPUT,
		MOD_INDEX_CV_INPUT,
		INPUTS_LEN
	};
	enum OutputId {
		MOD_CV_OUTPUT,
		MOD_AUDIO_OUTPUT,
		PRIN_OUTPUT_1,
		PRIN_OUTPUT_2,
		OUTPUTS_LEN
	};
	enum LightId {
		ENUMS(TABLE_LIGHT, 8 * 2), // green/red pairs, index 0 = table "1"
		ENUMS(MOD_OSC_LIGHT, 2),
		MOD_MORPH_LIGHT,
		MOD_WARP_LIGHT,
		MOD_PTCH_LIGHT,
		MORPH_GREEN_LIGHT,
		MORPH_RED_LIGHT,
		MEMSKEW_GREEN_LIGHT,
		MEMSKEW_RED_LIGHT,
		RANGE_TRACK_LIGHT,
		RANGE_HIGH_LIGHT,
		RANGE_LOW_LIGHT,
		SHAPE_SAW_LIGHT,
		SHAPE_RECT_LIGHT,
		SHAPE_TRI_LIGHT,
		LIGHTS_LEN
	};

	SharedDSP instrument;

	// Set by the menu, and handed to the instrument by the audio thread.
	SharedDSP::Tone tone;

	dsp::BooleanTrigger buttonTriggers[SharedDSP::BUTTON_LAST];
	dsp::ClockDivider lightDivider;

	Twist() {
		config(PARAMS_LEN, INPUTS_LEN, OUTPUTS_LEN, LIGHTS_LEN);

		// 27.5 Hz to 7040 Hz, exactly eight octaves, as on the original.
		configParam(PRIN_COARSE_PARAM, 0.f, 1.f, 0.5f, "Principal frequency", " Hz", 256.f, 27.5f);
		configParam(PRIN_FINE_PARAM, -1.f, 1.f, 0.f, "Principal fine tune", " cents", 0.f, 150.f);
		configParam(PRIN_FM_PARAM, 0.f, 1.f, 0.f, "Principal FM depth", "%", 0.f, 100.f);
		// Documented preset value: full, so the CV input is 1 V/oct out of the box.
		configParam(PRIN_CV_ATTEN_PARAM, -1.f, 1.f, 1.f, "Principal pitch CV amount", "%", 0.f, 100.f);

		configParam(MORPH_PARAM, 0.f, 1.f, 0.f, "Morph", "%", 0.f, 100.f);
		configParam(MORPH_ATTEN_PARAM, -1.f, 1.f, 0.f, "Morph CV amount", "%", 0.f, 100.f);
		configParam(WARP_PARAM, 0.f, 1.f, 0.f, "Warp", "%", 0.f, 100.f);
		configParam(WARP_ATTEN_PARAM, -1.f, 1.f, 0.f, "Warp CV amount", "%", 0.f, 100.f);

		configParam(MOD_COARSE_PARAM, 0.f, 1.f, 0.5f, "Modulation frequency");
		configParam(MOD_FINE_PARAM, -1.f, 1.f, 0.f, "Modulation fine tune", " cents", 0.f, 200.f);
		configParam(MOD_FM_PARAM, 0.f, 1.f, 0.f, "Modulation FM depth", "%", 0.f, 100.f);
		configParam(MOD_CV_ATTEN_PARAM, -1.f, 1.f, 1.f, "Modulation pitch CV amount", "%", 0.f, 100.f);

		configParam(MOD_INDEX_PARAM, 0.f, 1.f, 0.f, "Modulation index", "%", 0.f, 100.f);
		configParam(MOD_INDEX_ATTEN_PARAM, -1.f, 1.f, 0.f, "Modulation index CV amount", "%", 0.f, 100.f);

		configButton(TIMBRE_GREEN_PARAM, "Green wavetable");
		configButton(TIMBRE_RED_PARAM, "Red wavetable");
		configButton(RANGE_PARAM, "Modulation oscillator range");
		configButton(SHAPE_PARAM, "Modulation oscillator shape");
		configButton(MOD_TYPE_PARAM, "Modulation destinations");

		configInput(PRIN_CV_INPUT, "Principal pitch (1V/oct)");
		configInput(PRIN_FM_INPUT, "Principal FM");
		configInput(MORPH_CV_INPUT, "Morph CV");
		configInput(WARP_CV_INPUT, "Warp CV");
		configInput(MOD_CV_INPUT, "Modulation pitch (1V/oct)");
		configInput(MOD_FM_INPUT, "Modulation FM");
		configInput(MOD_INDEX_CV_INPUT, "Modulation index CV");

		configOutput(MOD_CV_OUTPUT, "Modulation oscillator CV");
		configOutput(MOD_AUDIO_OUTPUT, "Modulation oscillator audio");
		configOutput(PRIN_OUTPUT_1, "Principal");
		configOutput(PRIN_OUTPUT_2, "Principal");

		lightDivider.setDivision(64);
		instrument.Init(APP->engine->getSampleRate());
	}

	void onSampleRateChange(const SampleRateChangeEvent& e) override {
		instrument.Init(e.sampleRate);
	}

	void process(const ProcessArgs& args) override {
		pressButton(SharedDSP::BUTTON_GREEN_TABLE, TIMBRE_GREEN_PARAM);
		pressButton(SharedDSP::BUTTON_RED_TABLE, TIMBRE_RED_PARAM);
		pressButton(SharedDSP::BUTTON_RANGE, RANGE_PARAM);
		pressButton(SharedDSP::BUTTON_SHAPE, SHAPE_PARAM);
		pressButton(SharedDSP::BUTTON_MOD_TYPE, MOD_TYPE_PARAM);

		SharedDSP::Controls c;
		c.prin_coarse = params[PRIN_COARSE_PARAM].getValue();
		c.prin_fine = params[PRIN_FINE_PARAM].getValue();
		c.prin_fm = params[PRIN_FM_PARAM].getValue();
		c.prin_cv_amt = params[PRIN_CV_ATTEN_PARAM].getValue();
		c.morph = params[MORPH_PARAM].getValue();
		c.morph_amt = params[MORPH_ATTEN_PARAM].getValue();
		c.warp = params[WARP_PARAM].getValue();
		c.warp_amt = params[WARP_ATTEN_PARAM].getValue();
		c.mod_coarse = params[MOD_COARSE_PARAM].getValue();
		c.mod_fine = params[MOD_FINE_PARAM].getValue();
		c.mod_fm = params[MOD_FM_PARAM].getValue();
		c.mod_cv_amt = params[MOD_CV_ATTEN_PARAM].getValue();
		c.mod_index = params[MOD_INDEX_PARAM].getValue();
		c.mod_index_amt = params[MOD_INDEX_ATTEN_PARAM].getValue();

		c.prin_cv = inputs[PRIN_CV_INPUT].getVoltage();
		c.prin_fm_cv = inputs[PRIN_FM_INPUT].getVoltage();
		c.morph_cv = inputs[MORPH_CV_INPUT].getVoltage();
		c.warp_cv = inputs[WARP_CV_INPUT].getVoltage();
		c.mod_cv = inputs[MOD_CV_INPUT].getVoltage();
		c.mod_fm_cv = inputs[MOD_FM_INPUT].getVoltage();
		c.mod_index_cv = inputs[MOD_INDEX_CV_INPUT].getVoltage();

		const SharedDSP::Outputs out = instrument.Process(c);

		outputs[PRIN_OUTPUT_1].setVoltage(5.f * out.principal);
		outputs[PRIN_OUTPUT_2].setVoltage(5.f * out.principal);
		outputs[MOD_AUDIO_OUTPUT].setVoltage(5.f * out.mod_audio);
		// The hardware's CV output is unipolar, roughly 0 to 8.6 V.
		outputs[MOD_CV_OUTPUT].setVoltage(8.6f * out.mod_cv);

		if (lightDivider.process()) {
			updateLights(args.sampleTime * lightDivider.getDivision());
			if (tone != instrument.GetTone())
				instrument.SetTone(tone);
		}
	}

	void pressButton(SharedDSP::Button button, ParamId param) {
		if (buttonTriggers[button].process(params[param].getValue() > 0.f))
			instrument.Press(button);
	}

	void updateLights(float dt) {
		const SharedDSP::Lights l = instrument.GetLights();

		for (int i = 0; i < SharedDSP::kNumTables; i++) {
			lights[TABLE_LIGHT + i * 2 + 0].setBrightness(l.table_green[i]);
			lights[TABLE_LIGHT + i * 2 + 1].setBrightness(l.table_red[i]);
		}

		lights[MORPH_GREEN_LIGHT].setBrightnessSmooth(l.morph_green, dt);
		lights[MORPH_RED_LIGHT].setBrightnessSmooth(l.morph_red, dt);

		lights[MOD_MORPH_LIGHT].setBrightness(l.mod_morph);
		lights[MOD_WARP_LIGHT].setBrightness(l.mod_warp);
		lights[MOD_PTCH_LIGHT].setBrightness(l.mod_pitch);

		lights[MEMSKEW_GREEN_LIGHT].setBrightness(l.memskew_green);
		lights[MEMSKEW_RED_LIGHT].setBrightness(l.memskew_red);

		lights[RANGE_TRACK_LIGHT].setBrightness(l.range_track);
		lights[RANGE_HIGH_LIGHT].setBrightness(l.range_high);
		lights[RANGE_LOW_LIGHT].setBrightness(l.range_low);

		lights[SHAPE_SAW_LIGHT].setBrightness(l.shape_saw);
		lights[SHAPE_RECT_LIGHT].setBrightness(l.shape_rect);
		lights[SHAPE_TRI_LIGHT].setBrightness(l.shape_tri);

		lights[MOD_OSC_LIGHT + 0].setBrightnessSmooth(l.mod_osc_green, dt);
		lights[MOD_OSC_LIGHT + 1].setBrightnessSmooth(l.mod_osc_red, dt);
	}

	json_t* dataToJson() override {
		const SharedDSP::State s = instrument.GetState();
		json_t* root = json_object();
		json_object_set_new(root, "greenTable", json_integer(s.green_table));
		json_object_set_new(root, "redTable", json_integer(s.red_table));
		json_object_set_new(root, "rangeMode", json_integer(s.range));
		json_object_set_new(root, "shapeMode", json_integer(s.shape));
		json_object_set_new(root, "modTypeMask", json_integer(s.mod_type));
		json_object_set_new(root, "aaMode", json_integer(s.aa_mode));
		json_object_set_new(root, "eqLow", json_real(tone.low));
		json_object_set_new(root, "eqMid", json_real(tone.mid));
		json_object_set_new(root, "eqHigh", json_real(tone.high));
		json_object_set_new(root, "level", json_real(tone.level));
		return root;
	}

	void dataFromJson(json_t* root) override {
		// SetState() clamps, so a hand-edited patch can't do any harm.
		SharedDSP::State s = instrument.GetState();
		if (json_t* j = json_object_get(root, "greenTable"))
			s.green_table = json_integer_value(j);
		if (json_t* j = json_object_get(root, "redTable"))
			s.red_table = json_integer_value(j);
		if (json_t* j = json_object_get(root, "rangeMode"))
			s.range = json_integer_value(j);
		if (json_t* j = json_object_get(root, "shapeMode"))
			s.shape = json_integer_value(j);
		if (json_t* j = json_object_get(root, "modTypeMask"))
			s.mod_type = json_integer_value(j);
		if (json_t* j = json_object_get(root, "aaMode"))
			s.aa_mode = json_integer_value(j);
		instrument.SetState(s);

		readDb(root, "eqLow", tone.low);
		readDb(root, "eqMid", tone.mid);
		readDb(root, "eqHigh", tone.high);
		readDb(root, "level", tone.level);
	}

	static void readDb(json_t* root, const char* key, float& db) {
		const float range = SharedDSP::kToneRangeDb;
		if (json_t* j = json_object_get(root, key))
			db = clamp((float) json_number_value(j), -range, range);
	}

	void onReset(const ResetEvent& e) override {
		Module::onReset(e);
		tone = SharedDSP::Tone();
	}
};


/** A menu slider for one of the tone controls. */
struct DbSlider : ui::Slider {
	struct DbQuantity : Quantity {
		std::string label;
		float* db;

		void setValue(float value) override {
			*db = clamp(value, getMinValue(), getMaxValue());
		}
		float getValue() override {
			return *db;
		}
		float getMinValue() override {
			return -SharedDSP::kToneRangeDb;
		}
		float getMaxValue() override {
			return SharedDSP::kToneRangeDb;
		}
		float getDefaultValue() override {
			return 0.f;
		}
		std::string getDisplayValueString() override {
			return string::f("%+.1f", *db);
		}
		std::string getLabel() override {
			return label;
		}
		std::string getUnit() override {
			return " dB";
		}
	};

	DbSlider(const std::string& label, float* db) {
		DbQuantity* q = new DbQuantity;
		q->label = label;
		q->db = db;
		quantity = q;
		box.size.x = 220.f;
	}
	~DbSlider() {
		delete quantity;
	}
};


struct TwistWidget : ModuleWidget {
	TwistWidget(Twist* module) {
		setModule(module);
		setPanel(createPanel(asset::plugin(pluginInstance, "res/Twist.svg")));

		addChild(createWidget<ScrewSilver>(Vec(RACK_GRID_WIDTH, 0)));
		addChild(createWidget<ScrewSilver>(Vec(box.size.x - 2 * RACK_GRID_WIDTH, 0)));
		addChild(createWidget<ScrewSilver>(Vec(RACK_GRID_WIDTH, RACK_GRID_HEIGHT - RACK_GRID_WIDTH)));
		addChild(createWidget<ScrewSilver>(Vec(box.size.x - 2 * RACK_GRID_WIDTH, RACK_GRID_HEIGHT - RACK_GRID_WIDTH)));

		// --- outputs -----------------------------------------------------
		addOutput(createOutputCentered<PJ301MPort>(mm2px(Vec(10.00, 11.50)), module, Twist::MOD_CV_OUTPUT));
		addOutput(createOutputCentered<PJ301MPort>(mm2px(Vec(22.00, 11.50)), module, Twist::MOD_AUDIO_OUTPUT));
		addOutput(createOutputCentered<PJ301MPort>(mm2px(Vec(58.00, 11.50)), module, Twist::PRIN_OUTPUT_1));
		addOutput(createOutputCentered<PJ301MPort>(mm2px(Vec(70.00, 11.50)), module, Twist::PRIN_OUTPUT_2));

		// --- modulation index --------------------------------------------
		addInput(createInputCentered<PJ301MPort>(mm2px(Vec(8.50, 23.00)), module, Twist::MOD_INDEX_CV_INPUT));
		addParam(createParamCentered<Trimpot>(mm2px(Vec(8.50, 34.50)), module, Twist::MOD_INDEX_ATTEN_PARAM));
		addParam(createParamCentered<RoundLargeBlackKnob>(mm2px(Vec(25.00, 30.00)), module, Twist::MOD_INDEX_PARAM));

		// --- mod type ------------------------------------------------------
		addParam(createParamCentered<VCVButton>(mm2px(Vec(30.90, 59.50)), module, Twist::MOD_TYPE_PARAM));
		addChild(createLightCentered<SmallLight<GreenLight>>(mm2px(Vec(12.60, 56.70)), module, Twist::MOD_MORPH_LIGHT));
		addChild(createLightCentered<SmallLight<GreenLight>>(mm2px(Vec(15.40, 59.60)), module, Twist::MOD_WARP_LIGHT));
		addChild(createLightCentered<SmallLight<GreenLight>>(mm2px(Vec(18.20, 62.60)), module, Twist::MOD_PTCH_LIGHT));

		// --- timbre ladder, bottom-to-top 1..c ----------------------------
		const float ladderY[8] = {48.40f, 45.10f, 40.90f, 37.00f, 32.80f, 28.70f, 24.40f, 20.30f};
		for (int i = 0; i < 8; i++) {
			addChild(createLightCentered<SmallLight<GreenRedLight>>(
				mm2px(Vec(40.80, ladderY[i])), module, Twist::TABLE_LIGHT + i * 2));
		}
		addParam(createParamCentered<VCVButton>(mm2px(Vec(38.40, 54.60)), module, Twist::TIMBRE_GREEN_PARAM));
		addParam(createParamCentered<VCVButton>(mm2px(Vec(45.40, 54.60)), module, Twist::TIMBRE_RED_PARAM));

		addParam(createParamCentered<RoundLargeBlackKnob>(mm2px(Vec(57.50, 31.70)), module, Twist::MORPH_PARAM));
		addChild(createLightCentered<SmallLight<GreenLight>>(mm2px(Vec(49.00, 40.60)), module, Twist::MORPH_GREEN_LIGHT));
		addChild(createLightCentered<SmallLight<RedLight>>(mm2px(Vec(65.50, 40.60)), module, Twist::MORPH_RED_LIGHT));
		addInput(createInputCentered<PJ301MPort>(mm2px(Vec(73.40, 22.90)), module, Twist::MORPH_CV_INPUT));
		addParam(createParamCentered<Trimpot>(mm2px(Vec(73.40, 35.20)), module, Twist::MORPH_ATTEN_PARAM));

		addParam(createParamCentered<RoundLargeBlackKnob>(mm2px(Vec(57.50, 53.60)), module, Twist::WARP_PARAM));
		addInput(createInputCentered<PJ301MPort>(mm2px(Vec(73.40, 46.10)), module, Twist::WARP_CV_INPUT));
		addParam(createParamCentered<Trimpot>(mm2px(Vec(73.50, 58.20)), module, Twist::WARP_ATTEN_PARAM));

		// --- modulation oscillator -----------------------------------------
		addChild(createLightCentered<SmallLight<GreenRedLight>>(mm2px(Vec(18.20, 69.80)), module, Twist::MOD_OSC_LIGHT));
		addParam(createParamCentered<RoundHugeBlackKnob>(mm2px(Vec(18.30, 85.00)), module, Twist::MOD_COARSE_PARAM));
		addParam(createParamCentered<Trimpot>(mm2px(Vec(32.60, 69.10)), module, Twist::MOD_FINE_PARAM));
		addChild(createLightCentered<SmallLight<GreenLight>>(mm2px(Vec(10.60, 97.60)), module, Twist::MEMSKEW_GREEN_LIGHT));
		addParam(createParamCentered<RoundBlackKnob>(mm2px(Vec(10.60, 106.30)), module, Twist::MOD_FM_PARAM));
		addInput(createInputCentered<PJ301MPort>(mm2px(Vec(10.60, 118.10)), module, Twist::MOD_FM_INPUT));
		addParam(createParamCentered<RoundBlackKnob>(mm2px(Vec(27.80, 106.30)), module, Twist::MOD_CV_ATTEN_PARAM));
		addInput(createInputCentered<PJ301MPort>(mm2px(Vec(27.60, 118.00)), module, Twist::MOD_CV_INPUT));

		addChild(createLightCentered<SmallLight<GreenLight>>(mm2px(Vec(39.80, 68.20)), module, Twist::RANGE_TRACK_LIGHT));
		addChild(createLightCentered<SmallLight<GreenLight>>(mm2px(Vec(39.80, 76.30)), module, Twist::RANGE_HIGH_LIGHT));
		addChild(createLightCentered<SmallLight<GreenLight>>(mm2px(Vec(39.80, 82.60)), module, Twist::RANGE_LOW_LIGHT));
		addParam(createParamCentered<VCVButton>(mm2px(Vec(40.00, 91.00)), module, Twist::RANGE_PARAM));
		addChild(createLightCentered<SmallLight<GreenLight>>(mm2px(Vec(36.60, 101.00)), module, Twist::SHAPE_SAW_LIGHT));
		addChild(createLightCentered<SmallLight<GreenLight>>(mm2px(Vec(36.60, 104.90)), module, Twist::SHAPE_RECT_LIGHT));
		addChild(createLightCentered<SmallLight<GreenLight>>(mm2px(Vec(36.60, 108.80)), module, Twist::SHAPE_TRI_LIGHT));
		addParam(createParamCentered<VCVButton>(mm2px(Vec(39.80, 114.70)), module, Twist::SHAPE_PARAM));

		// --- principal oscillator ------------------------------------------
		addParam(createParamCentered<RoundHugeBlackKnob>(mm2px(Vec(62.70, 85.00)), module, Twist::PRIN_COARSE_PARAM));
		addParam(createParamCentered<Trimpot>(mm2px(Vec(76.40, 69.10)), module, Twist::PRIN_FINE_PARAM));
		addChild(createLightCentered<SmallLight<RedLight>>(mm2px(Vec(56.30, 97.60)), module, Twist::MEMSKEW_RED_LIGHT));
		addParam(createParamCentered<RoundBlackKnob>(mm2px(Vec(56.40, 106.30)), module, Twist::PRIN_FM_PARAM));
		addInput(createInputCentered<PJ301MPort>(mm2px(Vec(56.20, 118.10)), module, Twist::PRIN_FM_INPUT));
		addParam(createParamCentered<RoundBlackKnob>(mm2px(Vec(73.40, 106.30)), module, Twist::PRIN_CV_ATTEN_PARAM));
		addInput(createInputCentered<PJ301MPort>(mm2px(Vec(73.40, 118.10)), module, Twist::PRIN_CV_INPUT));
	}

	void appendContextMenu(Menu* menu) override {
		Twist* module = getModule<Twist>();

		menu->addChild(new MenuSeparator);
		// The original is a digital instrument whose aliasing is part of its
		// character, so "off" is both the default and the faithful setting.
		menu->addChild(createIndexSubmenuItem("Anti-aliasing",
			{"Off (authentic)", "ADAA", "ADAA + 4x oversampling"},
			[module]() {
				return module->instrument.GetState().aa_mode;
			},
			[module](int i) {
				module->instrument.SetAaMode(i);
			}));

		menu->addChild(new MenuSeparator);
		menu->addChild(createMenuLabel("Principal output (double-click to reset)"));
		menu->addChild(new DbSlider("Low (120 Hz)", &module->tone.low));
		menu->addChild(new DbSlider("Mid (800 Hz)", &module->tone.mid));
		menu->addChild(new DbSlider("High (5 kHz)", &module->tone.high));
		menu->addChild(new DbSlider("Level", &module->tone.level));
	}
};


Model* modelTwist = createModel<Twist, TwistWidget>("Twist");
